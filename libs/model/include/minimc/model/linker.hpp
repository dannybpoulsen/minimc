#ifndef _MODEL_LINKER__
#define _MODEL_LINKER__

#include "minimc/model/program.hpp"

#include <expected>
#include <functional>
#include <string>
#include <vector>

namespace MiniMC::Model {

  enum class LinkErrorCode {
    DuplicateFunction,
    DuplicateExternalFunction,
    UnresolvedExternalFunction,
    FunctionSignatureMismatch,
    InvalidFunctionDeclaration,
    InvalidFunctionReference,
    TooManyFunctions,
    TooManyHeapBlocks,
    TooManyMemorySpaces,
    UnsupportedAggregateRelocation
  };

  struct LinkError {
    LinkErrorCode code;
    std::string symbol;
  };

  class ProgramLinker {
  public:
    // Programs are referenced, not owned; keep them alive while using this linker.
    ProgramLinker& addProgram(const Program& program);
    // Function/location/heap IDs in numeric references are source-local.
    // Symbolic references may resolve across programs; declared externals match by linkage key.
    std::expected<Program_ptr, LinkError> link() const;

  private:
    std::vector<std::reference_wrapper<const Program>> programs;
  };

  // Links two complete programs without modifying either input. Duplicate
  // fully qualified function names, unresolved external functions, and dangling
  // function references are errors.
  std::expected<Program_ptr, LinkError> linkPrograms(const Program& first, const Program& second);

}

#endif
