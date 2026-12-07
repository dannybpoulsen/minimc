#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN

#include "doctest/doctest.h"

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
  std::vector<Register_ptr> heap_registers;
  for (auto& block : result.value()->getHeapLayout().blocks()) {
    heap_ids.push_back(block.baseobj->getValue().base);
    heap_registers.push_back(block.heap_register);
  }
  REQUIRE(heap_ids.size() == 2);
  CHECK(heap_ids[0] != heap_ids[1]);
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
