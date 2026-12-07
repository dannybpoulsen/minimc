#include "program_processing.hpp"

#include "minimc/model/checkers/structuralchecker.hpp"
#include "minimc/model/checkers/typechecker.hpp"
#include "minimc/model/modifications/modifications.hpp"

bool checkProgram(MiniMC::Model::Program& program, MiniMC::Support::Messager& messager) {
  return MiniMC::Model::Checkers::TypeChecker{messager}.Check(program) &&
    MiniMC::Model::Checkers::StructuralChecker{messager}.Check(program);
}

MiniMC::Model::Program transformProgram(
  MiniMC::Model::Program&& program,
  const transform_options& options,
  MiniMC::Support::Messager&) {
  MiniMC::Model::Modifications::ProgramManager manager;
  using namespace MiniMC::Model::Modifications;

  if (options.loadasserts) {
    manager.add<InstrumentLoads>();
  }
  if (options.lower_phi) {
    manager.add<LowerPhi>();
  }
  return manager(std::move(program));
}
