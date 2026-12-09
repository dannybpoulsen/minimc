#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN

#include "doctest/doctest.h"

#include "compiler.hpp"
#include "minimc/model/linker.hpp"
#include "whiley/parser.hpp"
#include "whiley/typechecker.hpp"

#include <sstream>

TEST_CASE("Whiley external functions become IR declarations") {
  std::istringstream input{
    "si64 result;\n"
    "extern fn native(si64 value) -> si64;\n"
    "result = native(1);\n"};
  auto parsed = Whiley::WParser{}.parse(input);
  REQUIRE(parsed);
  auto whiley_program = parsed.get();
  REQUIRE(Whiley::TypeChecker{}.CheckProgram(whiley_program));

  auto program = MiniMC::Loaders::whiley::Compiler{}.compile(whiley_program, "whiley");
  REQUIRE(program.getFunctionDeclarations().size() == 1);
  const auto& declaration = program.getFunctionDeclarations().front();
  CHECK(declaration.key.name_space.empty());
  CHECK(declaration.key.name == "native");
  REQUIRE(declaration.signature.parameters.size() == 1);
  CHECK(*declaration.signature.parameters.front() == *MiniMC::Model::I64Type::get());
  CHECK(*declaration.signature.return_type == *MiniMC::Model::I64Type::get());

  auto linked = MiniMC::Model::ProgramLinker{}.addProgram(program).link();
  REQUIRE_FALSE(linked);
  CHECK(linked.error().code == MiniMC::Model::LinkErrorCode::UnresolvedExternalFunction);
  CHECK(linked.error().symbol == "native");

  std::istringstream implementation_input{
    "fn native(si64 value) -> si64 {\n"
    "  return value;\n"
    "}\n"
    "skip;\n"};
  auto implementation_parse = Whiley::WParser{}.parse(implementation_input);
  REQUIRE(implementation_parse);
  auto implementation_source = implementation_parse.get();
  REQUIRE(Whiley::TypeChecker{}.CheckProgram(implementation_source));
  auto implementation =
    MiniMC::Loaders::whiley::Compiler{}.compile(implementation_source, "implementation");

  auto resolved = MiniMC::Model::ProgramLinker{}
                    .addProgram(program)
                    .addProgram(implementation)
                    .link();
  REQUIRE(resolved);
  CHECK(resolved.value()->getFunctionDeclarations().empty());
}

TEST_CASE("Whiley calls support parameter expressions with instructions") {
  std::istringstream input{
    "param ui8 s;\n"
    "fn hh(ui8 i) -> ui8 {\n"
    "  return i;\n"
    "}\n"
    "s = hh((10 as ui8));\n"};
  auto parsed = Whiley::WParser{}.parse(input);
  REQUIRE(parsed);
  auto whiley_program = parsed.get();
  REQUIRE(Whiley::TypeChecker{}.CheckProgram(whiley_program));

  auto program = MiniMC::Loaders::whiley::Compiler{}.compile(whiley_program, "whiley");
  CHECK(program.getFunctions().size() == 2);
  const auto& edges = program.getFunction(1)->getCFA().getEdges();
  REQUIRE(edges.size() == 2);
  CHECK_NOTHROW(edges[0]->getInstructions().begin()->getAs<MiniMC::Model::VMInstructionCode::Assign>());
  CHECK_NOTHROW(edges[1]->getInstructions().begin()->getAs<MiniMC::Model::VMInstructionCode::Call>());
}
