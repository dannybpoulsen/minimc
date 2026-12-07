#ifndef _MODEL_LINKER__
#define _MODEL_LINKER__

#include "minimc/model/program.hpp"

#include <expected>
#include <string>

namespace MiniMC::Model {

  enum class LinkErrorCode {
    DuplicateFunction,
    InvalidFunctionReference,
    TooManyFunctions,
    TooManyHeapBlocks,
    UnsupportedAggregateRelocation
  };

  struct LinkError {
    LinkErrorCode code;
    std::string symbol;
  };

  // Links two complete programs without modifying either input. Duplicate
  // fully qualified function names and dangling function references are errors.
  std::expected<Program_ptr, LinkError> linkPrograms(const Program& first, const Program& second);

}

#endif
