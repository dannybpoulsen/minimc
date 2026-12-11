#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN

#include "doctest/doctest.h"

#include "minimc/model/checkers/typechecker.hpp"
#include "minimc/model/linker.hpp"

using namespace MiniMC::Model;

Function_ptr addFunction(Program& program,
                         const std::string& name,
                         Value_ptr target = nullptr,
                         std::vector<Value_ptr> parameters = {}) {
  auto function_symbol = program.getRootFrame().makeSymbol(name);
  auto frame = program.getRootFrame().create(name);
  CFA cfa;
  auto entry = cfa.makeLocation(frame.makeSymbol("entry"), LocationInfo{LocFlags{}, frame});
  auto exit = cfa.makeLocation(frame.makeSymbol("exit"), LocationInfo{LocFlags{}, frame});
  cfa.setInitial(entry);

  InstructionStream instructions;
  if (target) {
    instructions.add<VMInstructionCode::Call>(nullptr, std::move(target), std::move(parameters));
  }
  cfa.makeEdge(entry, exit, std::move(instructions));
  auto function = program.addFunction(function_symbol,
                                       {},
                                       VoidType::get(),
                                       std::move(cfa),
                                       false,
                                       frame);
  program.addEntryPoint(function_symbol);
  return function;
}

Function_ptr addExternalFunction(Program& program,
                                const std::string& name,
                                ExternalFunctionKey key,
                                std::vector<Type_ptr> parameter_types = {},
                                Type_ptr return_type = VoidType::get(),
                                bool varargs = false) {
  auto function_symbol = program.getRootFrame().makeSymbol(name);
  auto frame = program.getRootFrame().create(name);
  std::vector<Symbol> parameters;
  for (std::size_t i = 0; i < parameter_types.size(); ++i) {
    parameters.push_back(
      frame.makeRegister("arg" + std::to_string(i), parameter_types[i])->getSymbol());
  }

  CFA cfa;
  auto entry = cfa.makeLocation(frame.makeSymbol("entry"), LocationInfo{LocFlags{}, frame});
  auto exit = cfa.makeLocation(frame.makeSymbol("exit"), LocationInfo{LocFlags{}, frame});
  cfa.setInitial(entry);
  cfa.makeEdge(entry, exit, InstructionStream{});
  return program.addFunction(function_symbol,
                             parameters,
                             std::move(return_type),
                             std::move(cfa),
                             varargs,
                             frame,
                             std::move(key));
}

FunctionSignature signature(std::vector<Type_ptr> parameters = {},
                            Type_ptr return_type = VoidType::get(),
                            bool varargs = false) {
  return FunctionSignature{std::move(parameters), std::move(return_type), varargs};
}

TEST_CASE("linking preserves distinct qualified function names and remaps IDs") {
  Program first{Frame{"first"}};
  Program second{Frame{"second"}};

  addFunction(first, "work");
  addFunction(second, "work");
  auto helper = addFunction(second, "helper");
  auto target = Pointer::make(pointer_t::makeFunctionPointer(helper->getID()));
  target->setType(PointerType::get());
  addFunction(second, "numeric_caller", target);
  auto symbolic_target = SymbolicConstant::make(second.getRootFrame().resolve("helper").value());
  symbolic_target->setType(PointerType::get());
  addFunction(second, "symbolic_caller", symbolic_target);

  auto result = linkPrograms(first, second);
  REQUIRE(result);
  const auto& linked = *result.value();
  REQUIRE(linked.getFunctions().size() == 5);
  CHECK(linked.getFunction(0)->getName() == "linked:source0_work");
  CHECK(linked.getFunction(1)->getName() == "linked:source1_work");
  const auto first_function_symbol = linked.getRootFrame().resolve("source0_work");
  REQUIRE(first_function_symbol);
  REQUIRE(std::holds_alternative<Function_ptr>(first_function_symbol->getUserData()));
  CHECK(std::get<Function_ptr>(first_function_symbol->getUserData()) == linked.getFunction(0));
  const auto second_function_symbol = linked.getRootFrame().resolve("source1_work");
  REQUIRE(second_function_symbol);
  REQUIRE(std::holds_alternative<Function_ptr>(second_function_symbol->getUserData()));
  CHECK(std::get<Function_ptr>(second_function_symbol->getUserData()) == linked.getFunction(1));
  CHECK(linked.getEntryPoints().size() == 5);
  CHECK(std::get<Function_ptr>(linked.getEntryPoints()[0].getUserData())->getID() == 0);
  CHECK(std::get<Function_ptr>(linked.getEntryPoints()[1].getUserData())->getID() == 1);

  const auto& linked_caller = linked.getFunction(3);
  const auto& call = linked_caller->getCFA().getEdges().front()->getInstructions().begin()->getAs<VMInstructionCode::Call>();
  const auto& call_value = call.getOps().function;
  REQUIRE(call_value);
  auto remapped_pointer = std::dynamic_pointer_cast<Pointer>(call_value);
  REQUIRE(remapped_pointer);
  CHECK(remapped_pointer->getValue().base == linked.getFunction(2)->getID());

  const auto& linked_symbolic_caller = linked.getFunction(4);
  const auto& symbolic_call = linked_symbolic_caller->getCFA().getEdges().front()->getInstructions().begin()->getAs<VMInstructionCode::Call>();
  const auto& symbolic_value = symbolic_call.getOps().function;
  auto remapped_symbol = std::dynamic_pointer_cast<SymbolicConstant>(symbolic_value);
  REQUIRE(remapped_symbol);
  REQUIRE(std::holds_alternative<Function_ptr>(remapped_symbol->getValue().getUserData()));
  CHECK(std::get<Function_ptr>(remapped_symbol->getValue().getUserData())->getID() == linked.getFunction(2)->getID());
  CHECK(std::dynamic_pointer_cast<Pointer>(target)->getValue().base == helper->getID());
}

TEST_CASE("linking rejects duplicate fully qualified function names") {
  Program first{Frame{"same"}};
  Program second{Frame{"same"}};
  addFunction(first, "work");
  addFunction(second, "work");

  auto result = linkPrograms(first, second);
  REQUIRE_FALSE(result);
  CHECK(result.error().code == LinkErrorCode::DuplicateFunction);
  CHECK(result.error().symbol == "same:work");
}

TEST_CASE("ProgramLinker accumulates programs one at a time") {
  Program first{Frame{"sequence_a"}};
  Program second{Frame{"sequence_b"}};
  Program third{Frame{"sequence_c"}};
  addFunction(first, "work");
  auto second_work = addFunction(second, "work");
  addFunction(third, "work");
  auto numeric_target = Pointer::make(pointer_t::makeFunctionPointer(0));
  numeric_target->setType(PointerType::get());
  addFunction(third, "numeric_caller", numeric_target);
  auto external_target = SymbolicConstant::make(second.getRootFrame().resolve("work").value());
  external_target->setType(PointerType::get());
  addFunction(third, "symbolic_caller", external_target);

  ProgramLinker linker;
  auto& chained = linker.addProgram(first).addProgram(second).addProgram(third);
  CHECK(&chained == &linker);

  auto result = linker.link();
  REQUIRE(result);
  REQUIRE(result.value()->getFunctions().size() == 5);
  CHECK(result.value()->getFunction(0)->getName() == "linked:source0_work");
  CHECK(result.value()->getFunction(1)->getName() == "linked:source1_work");
  CHECK(result.value()->getFunction(2)->getName() == "linked:source2_work");
  const auto& numeric_call = result.value()->getFunction(3)->getCFA().getEdges().front()
                                 ->getInstructions().begin()->getAs<VMInstructionCode::Call>();
  const auto numeric_value = std::dynamic_pointer_cast<Pointer>(numeric_call.getOps().function);
  REQUIRE(numeric_value);
  CHECK(numeric_value->getValue().base == result.value()->getFunction(2)->getID());
  const auto& symbolic_call = result.value()->getFunction(4)->getCFA().getEdges().front()
                                  ->getInstructions().begin()->getAs<VMInstructionCode::Call>();
  const auto symbolic_value = std::dynamic_pointer_cast<SymbolicConstant>(symbolic_call.getOps().function);
  REQUIRE(symbolic_value);
  REQUIRE(std::holds_alternative<Function_ptr>(symbolic_value->getValue().getUserData()));
  CHECK(std::get<Function_ptr>(symbolic_value->getValue().getUserData())->getID() ==
        result.value()->getFunction(1)->getID());
  CHECK(std::get<Function_ptr>(second.getRootFrame().resolve("work")->getUserData()) == second_work);
}

TEST_CASE("ProgramLinker supports empty and single-program inputs") {
  Program empty;
  auto empty_result = ProgramLinker{}.link();
  REQUIRE(empty_result);
  CHECK(empty_result.value()->getFunctions().empty());

  addFunction(empty, "main");
  ProgramLinker linker;
  auto result = linker.addProgram(empty).link();
  REQUIRE(result);
  REQUIRE(result.value()->getFunctions().size() == 1);
  CHECK(result.value()->getFunction(0)->getName() == "linked:source0_main");
}

TEST_CASE("linked function frames use the renamed function symbol") {
  Program original{Frame{"original"}};
  auto function_symbol = original.getRootFrame().makeSymbol("worker");
  auto frame = original.getRootFrame().create("worker");
  frame.makeRegister("local", I32Type::get());

  CFA cfa;
  auto entry = cfa.makeLocation(frame.makeSymbol("entry"), LocationInfo{LocFlags{}, frame});
  auto exit = cfa.makeLocation(frame.makeSymbol("exit"), LocationInfo{LocFlags{}, frame});
  cfa.setInitial(entry);
  cfa.makeEdge(entry, exit, InstructionStream{});
  auto function = original.addFunction(function_symbol,
                                       {},
                                       VoidType::get(),
                                       std::move(cfa),
                                       false,
                                       frame);
  original.addEntryPoint(function_symbol);

  auto result = ProgramLinker{}.addProgram(original).link();
  REQUIRE(result);
  REQUIRE(result.value()->getFunctions().size() == 1);
  auto linked_frame = result.value()->getFunction(0)->getFrame();
  auto registers = linked_frame.local_registers();
  auto register_iterator = registers.begin();
  REQUIRE(register_iterator != registers.end());
  CHECK(std::get<0>(*register_iterator).getFullName() == "linked:source0_worker:local");
}

TEST_CASE("linking reports references to missing function IDs") {
  Program first{Frame{"caller"}};
  Program second{Frame{"empty"}};
  auto target = Pointer::make(pointer_t::makeFunctionPointer(17));
  target->setType(PointerType::get());
  addFunction(first, "main", target);

  auto result = linkPrograms(first, second);
  REQUIRE_FALSE(result);
  CHECK(result.error().code == LinkErrorCode::InvalidFunctionReference);
  CHECK(result.error().symbol == "17");
}

TEST_CASE("linking rewrites root register references in call arguments") {
  Program first{Frame{"globals"}};
  Program second{Frame{"empty"}};
  auto global = first.getRootFrame().makeRegister("counter", I32Type::get(), RegType::CPU);
  auto target = Pointer::make(pointer_t::makeFunctionPointer(0));
  target->setType(PointerType::get());
  addFunction(first, "main", target, {makeRegisterValue(*global)});

  auto result = linkPrograms(first, second);
  REQUIRE(result);
  const auto& call = result.value()->getFunction(0)->getCFA().getEdges().front()->getInstructions().begin()->getAs<VMInstructionCode::Call>();
  const auto& argument = call.getOps().params.front();
  auto symbolic = std::dynamic_pointer_cast<SymbolicConstant>(argument);
  REQUIRE(symbolic);
  const auto linked_symbol = symbolic->getValue();
  REQUIRE(std::holds_alternative<Register_ptr>(linked_symbol.getUserData()));
  const auto& linked_register = std::get<Register_ptr>(linked_symbol.getUserData());
  CHECK(linked_register != global);
  CHECK(linked_register->getRegType() == RegType::CPU);
}

TEST_CASE("linking remaps colliding heap identities and heap registers") {
  Program first{Frame{"heap_a"}};
  Program second{Frame{"heap_b"}};
  auto first_register = first.getRootFrame().makeRegister("memory_a", MemoryType::get(), RegType::Persistent);
  auto second_register = second.getRootFrame().makeRegister("memory_b", MemoryType::get(), RegType::Persistent);
  auto first_symbol = first.getRootFrame().makeSymbol("global");
  auto second_symbol = second.getRootFrame().makeSymbol("global");
  first.getHeapLayout().addBlock(first_symbol, pointer_t::makeHeapPointer(1, 0), 8, first_register);
  second.getHeapLayout().addBlock(second_symbol, pointer_t::makeHeapPointer(1, 0), 8, second_register);

  auto result = linkPrograms(first, second);
  REQUIRE(result);
  std::vector<func_t> heap_ids;
  std::vector<memory_space_t> memory_space_ids;
  std::vector<Register_ptr> heap_registers;
  for (auto& block : result.value()->getHeapLayout().blocks()) {
    heap_ids.push_back(block.baseobj->getValue().base);
    memory_space_ids.push_back(block.baseobj->getValue().getMemorySpaceId());
    heap_registers.push_back(block.heap_register);
  }
  REQUIRE(heap_ids.size() == 2);
  CHECK(heap_ids[0] != heap_ids[1]);
  REQUIRE(result.value()->getMemorySpaceId(*heap_registers[0]));
  REQUIRE(result.value()->getMemorySpaceId(*heap_registers[1]));
  CHECK(memory_space_ids[0] == *result.value()->getMemorySpaceId(*heap_registers[0]));
  CHECK(memory_space_ids[1] == *result.value()->getMemorySpaceId(*heap_registers[1]));
  CHECK(memory_space_ids[0] != memory_space_ids[1]);
  CHECK(heap_registers[0] != first_register);
  CHECK(heap_registers[1] != second_register);
}

TEST_CASE("linking reports aggregate values that may contain relocated pointers") {
  Program first{Frame{"aggregate_a"}};
  Program second{Frame{"aggregate_b"}};
  addFunction(first, "main");
  addFunction(second, "main");

  AggregateConstantBuilder aggregate_builder;
  aggregate_builder << I64Integer::make(42);
  auto aggregate = aggregate_builder.build();
  auto heap_symbol = second.getRootFrame().makeSymbol("aggregate");
  second.getHeapLayout().addBlock(heap_symbol, pointer_t::makeHeapPointer(1, 0), 8, nullptr, aggregate);

  auto result = linkPrograms(first, second);
  REQUIRE_FALSE(result);
  CHECK(result.error().code == LinkErrorCode::UnsupportedAggregateRelocation);
}

TEST_CASE("external declarations resolve by linkage key across source namespaces") {
  Program caller{Frame{"caller_namespace"}};
  Program implementation{Frame{"implementation_namespace"}};
  const ExternalFunctionKey key{"runtime", "transform"};
  const auto declaration_symbol = caller.getRootFrame().makeSymbol("local_transform");
  caller.declareFunction(declaration_symbol, key, signature());
  auto target = SymbolicConstant::make(declaration_symbol);
  target->setType(PointerType::get());
  addFunction(caller, "main", target);
  auto implementation_function = addExternalFunction(implementation, "actual_implementation", key);

  CHECK(Checkers::TypeChecker{MiniMC::Support::Messager{}}.Check(caller));
  auto result = ProgramLinker{}.addProgram(caller).addProgram(implementation).link();
  REQUIRE(result);
  REQUIRE(result.value()->getFunctions().size() == 2);
  CHECK(result.value()->getFunctionDeclarations().empty());

  const auto& call = result.value()->getFunction(0)->getCFA().getEdges().front()
                       ->getInstructions().begin()->getAs<VMInstructionCode::Call>();
  const auto linked_target = std::dynamic_pointer_cast<SymbolicConstant>(call.getOps().function);
  REQUIRE(linked_target);
  REQUIRE(std::holds_alternative<Function_ptr>(linked_target->getValue().getUserData()));
  CHECK(std::get<Function_ptr>(linked_target->getValue().getUserData())->getID() ==
        result.value()->getFunction(1)->getID());
  CHECK(std::get<Function_ptr>(implementation.getRootFrame().resolve("actual_implementation")->getUserData()) ==
        implementation_function);
}

TEST_CASE("external declarations resolve to a definition in the same program") {
  Program program{Frame{"same_program"}};
  const ExternalFunctionKey key{"runtime", "operation"};
  auto declaration_symbol = program.getRootFrame().makeSymbol("operation_alias");
  program.declareFunction(declaration_symbol, key, signature({}, I32Type::get()));
  addExternalFunction(program, "implementation", key, {}, I32Type::get());

  auto result = ProgramLinker{}.addProgram(program).link();
  REQUIRE(result);
  REQUIRE(result.value()->getFunctions().size() == 1);
}

TEST_CASE("compatible repeated external declarations share one definition") {
  Program first{Frame{"first_client"}};
  Program second{Frame{"second_client"}};
  Program implementation{Frame{"library"}};
  const ExternalFunctionKey key{"math", "combine"};
  first.declareFunction(first.getRootFrame().makeSymbol("combine_a"),
                        key,
                        signature({I32Type::get(), I64Type::get()}, I32Type::get()));
  second.declareFunction(second.getRootFrame().makeSymbol("combine_b"),
                         key,
                         signature({I32Type::get(), I64Type::get()}, I32Type::get()));
  addExternalFunction(
    implementation, "combine_impl", key, {I32Type::get(), I64Type::get()}, I32Type::get());

  auto result = ProgramLinker{}.addProgram(first).addProgram(second).addProgram(implementation).link();
  REQUIRE(result);
  CHECK(result.value()->getFunctions().size() == 1);
}

TEST_CASE("linking rejects incompatible repeated external declarations") {
  Program first{Frame{"first_client"}};
  Program second{Frame{"second_client"}};
  Program implementation{Frame{"library"}};
  const ExternalFunctionKey key{"math", "combine"};
  first.declareFunction(
    first.getRootFrame().makeSymbol("combine_a"), key, signature({I32Type::get()}));
  second.declareFunction(
    second.getRootFrame().makeSymbol("combine_b"), key, signature({I64Type::get()}));
  addExternalFunction(implementation, "combine_impl", key, {I32Type::get()});

  auto result = ProgramLinker{}.addProgram(first).addProgram(second).addProgram(implementation).link();
  REQUIRE_FALSE(result);
  CHECK(result.error().code == LinkErrorCode::FunctionSignatureMismatch);
}

TEST_CASE("linking rejects unresolved external declarations") {
  Program program{Frame{"client"}};
  const ExternalFunctionKey key{"library", "missing"};
  program.declareFunction(
    program.getRootFrame().makeSymbol("missing"), key, signature({}, VoidType::get()));

  auto result = ProgramLinker{}.addProgram(program).link();
  REQUIRE_FALSE(result);
  CHECK(result.error().code == LinkErrorCode::UnresolvedExternalFunction);
  CHECK(result.error().symbol == "library::missing");
}

TEST_CASE("linking rejects invalid external declarations") {
  Program invalid_key{Frame{"invalid_key"}};
  invalid_key.declareFunction(
    invalid_key.getRootFrame().makeSymbol("missing_name"), ExternalFunctionKey{"library", ""}, signature());
  auto invalid_key_result = ProgramLinker{}.addProgram(invalid_key).link();
  REQUIRE_FALSE(invalid_key_result);
  CHECK(invalid_key_result.error().code == LinkErrorCode::InvalidFunctionDeclaration);

  Program invalid_entry{Frame{"invalid_entry"}};
  auto declaration = invalid_entry.getRootFrame().makeSymbol("entry");
  invalid_entry.declareFunction(
    declaration, ExternalFunctionKey{"library", "entry"}, signature());
  invalid_entry.addEntryPoint(declaration);
  addExternalFunction(invalid_entry, "implementation", ExternalFunctionKey{"library", "entry"});
  auto invalid_entry_result = ProgramLinker{}.addProgram(invalid_entry).link();
  REQUIRE_FALSE(invalid_entry_result);
  CHECK(invalid_entry_result.error().code == LinkErrorCode::InvalidFunctionReference);
}

TEST_CASE("linking rejects duplicate external definitions") {
  Program first{Frame{"first"}};
  Program second{Frame{"second"}};
  const ExternalFunctionKey key{"library", "same"};
  addExternalFunction(first, "one", key);
  addExternalFunction(second, "two", key);

  auto result = ProgramLinker{}.addProgram(first).addProgram(second).link();
  REQUIRE_FALSE(result);
  CHECK(result.error().code == LinkErrorCode::DuplicateExternalFunction);
  CHECK(result.error().symbol == "library::same");
}

TEST_CASE("linking rejects mismatched external function signatures") {
  SUBCASE("parameter type") {
    Program declaration{Frame{"client"}};
    Program implementation{Frame{"library"}};
    const ExternalFunctionKey key{"library", "convert"};
    declaration.declareFunction(
      declaration.getRootFrame().makeSymbol("convert"), key, signature({I32Type::get()}));
    addExternalFunction(implementation, "convert_impl", key, {I64Type::get()});
    auto result = ProgramLinker{}.addProgram(declaration).addProgram(implementation).link();
    REQUIRE_FALSE(result);
    CHECK(result.error().code == LinkErrorCode::FunctionSignatureMismatch);
  }

  SUBCASE("return type") {
    Program declaration{Frame{"client"}};
    Program implementation{Frame{"library"}};
    const ExternalFunctionKey key{"library", "convert"};
    declaration.declareFunction(
      declaration.getRootFrame().makeSymbol("convert"), key, signature({}, I32Type::get()));
    addExternalFunction(implementation, "convert_impl", key, {}, I64Type::get());
    auto result = ProgramLinker{}.addProgram(declaration).addProgram(implementation).link();
    REQUIRE_FALSE(result);
    CHECK(result.error().code == LinkErrorCode::FunctionSignatureMismatch);
  }

  SUBCASE("varargs") {
    Program declaration{Frame{"client"}};
    Program implementation{Frame{"library"}};
    const ExternalFunctionKey key{"library", "convert"};
    declaration.declareFunction(
      declaration.getRootFrame().makeSymbol("convert"), key, signature({}, VoidType::get(), true));
    addExternalFunction(implementation, "convert_impl", key);
    auto result = ProgramLinker{}.addProgram(declaration).addProgram(implementation).link();
    REQUIRE_FALSE(result);
    CHECK(result.error().code == LinkErrorCode::FunctionSignatureMismatch);
  }
}

TEST_CASE("external functions with different linkage namespaces do not match") {
  Program declaration{Frame{"client"}};
  Program implementation{Frame{"library"}};
  declaration.declareFunction(declaration.getRootFrame().makeSymbol("work"),
                              ExternalFunctionKey{"declared_namespace", "work"},
                              signature());
  addExternalFunction(
    implementation, "work_impl", ExternalFunctionKey{"other_namespace", "work"});

  auto result = ProgramLinker{}.addProgram(declaration).addProgram(implementation).link();
  REQUIRE_FALSE(result);
  CHECK(result.error().code == LinkErrorCode::UnresolvedExternalFunction);
  CHECK(result.error().symbol == "declared_namespace::work");
}

TEST_CASE("distinct external linkage namespaces remain separate") {
  Program first{Frame{"same_source"}};
  Program second{Frame{"same_source"}};
  addExternalFunction(first, "work", ExternalFunctionKey{"namespace_a", "work"});
  addExternalFunction(second, "work", ExternalFunctionKey{"namespace_b", "work"});

  auto result = ProgramLinker{}.addProgram(first).addProgram(second).link();
  REQUIRE(result);
  REQUIRE(result.value()->getFunctions().size() == 2);
  const auto& first_key = result.value()->getFunction(0)->getExternalLinkageKey();
  const auto& second_key = result.value()->getFunction(1)->getExternalLinkageKey();
  REQUIRE(first_key);
  REQUIRE(second_key);
  CHECK(first_key->name_space == "namespace_a");
  CHECK(second_key->name_space == "namespace_b");
}

TEST_CASE("internal definitions do not satisfy external declarations") {
  Program declaration{Frame{"client"}};
  Program implementation{Frame{"library"}};
  declaration.declareFunction(declaration.getRootFrame().makeSymbol("work"),
                              ExternalFunctionKey{"library", "work"},
                              signature());
  addFunction(implementation, "work");

  auto result = ProgramLinker{}.addProgram(declaration).addProgram(implementation).link();
  REQUIRE_FALSE(result);
  CHECK(result.error().code == LinkErrorCode::UnresolvedExternalFunction);
}
