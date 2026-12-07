#ifndef _PROGRAM_PROCESSING__
#define _PROGRAM_PROCESSING__

#include "options.hpp"
#include "minimc/model/program.hpp"
#include "minimc/support/feedback.hpp"

bool checkProgram(MiniMC::Model::Program&, MiniMC::Support::Messager&);
MiniMC::Model::Program transformProgram(
  MiniMC::Model::Program&&,
  const transform_options&,
  MiniMC::Support::Messager&);

#endif
