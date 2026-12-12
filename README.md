# MiniMC

MiniMC is a C++23 model-checking project for analyzing program behavior and
reachability. It loads programs through several input front ends, lowers them
to a common intermediate model, and uses configurable analyses to check
whether an assertion violation can be reached.

## Features

- Concrete, symbolic, and fuzzy concrete configurable program analyses
- LLVM IR, MiniMC model, and Whiley input loaders
- A virtual machine and interactive simulator
- DFS/BFS reachability search
- Program linking with function and heap-identity remapping
- CTest-based unit and program-level tests

## Build

Configure an out-of-source build and compile the `minimc` executable:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

The executable is built at `build/bin/minimc`.

### Prerequisites

The project requires:

- A C++23 compiler
- CMake 3.10 or newer
- LLVM
- Flex and Bison
- Boost.Program_options
- Git
- Python 3 with PyYAML and Jinja2 for ISA code generation

The devcontainer provides these tools on Arch Linux. Build and test it through
VS Code Dev Containers or with the repository's devcontainer configuration.

CMake finds local LLVM and SMT/loader dependencies when available. It otherwise
fetches LLVM, SMTLib, and Whiley dependencies as declared in `dependencies/`.
An internet connection may therefore be required for a clean build.

## Tests

Run the complete configured test suite:

```sh
ctest --test-dir build --output-on-failure
```

The test build adds LLVM-generated program tests when `clang` is available.
List tests and run a targeted test by name:

```sh
ctest --test-dir build -N
ctest --test-dir build -R '<test-regex>' --output-on-failure
```

The test tree contains:

- `tests/coded/` — direct C++ unit tests for instructions and symbolic state
- `tests/programs/c/` — C programs compiled to LLVM IR
- `tests/programs/llvm/` — LLVM IR program fixtures
- `libs/*/tests/` and `libs/*/*/tests/` — library-level tests

## Command-line usage

MiniMC accepts input files, options, and a subcommand:

```text
build/bin/minimc [OPTIONS] INPUT [INPUT ...] SUBCOMMAND
```

Show all supported options and registered subcommands:

```sh
build/bin/minimc --help
```

### Reachability analysis

The `mc` subcommand searches for an assertion violation:

```sh
build/bin/minimc program.ll mc
build/bin/minimc program.ll mc --mc.symbolic
build/bin/minimc program.ll mc --mc.fuzz 100
```

Analysis options:

- `mc` — concrete execution by default
- `--mc.symbolic` — symbolic execution
- `--mc.fuzz N` — fuzzy concrete execution with sample count `N`
- `--mc.strategy BFS|DFS` — reachability search strategy
- `--mc.all` — continue searching for all violations
- `--mc.concretize` — print concretized symbolic states

Example with LLVM entry-point and stack options:

```sh
build/bin/minimc program.ll \
  --LLVM.entry main \
  --LLVM.stack 1048576 \
  mc
```

Use `--smt.solver` to select an available SMT backend.

### Other subcommands

```sh
# Convert an input program to MiniMC's textual model
build/bin/minimc program.ll convert

# Enter the interactive concrete simulator
build/bin/minimc program.ll cli

# Generate test cases for a function (main by default)
build/bin/minimc program.ll gencases
build/bin/minimc program.ll gencases --gencases.function other

# Dump program symbols
build/bin/minimc program.ll symbols

# Link the positional input with additional programs
build/bin/minimc first.ll link --link.inputs second.ll third.ll
```

You can also configure a run with `--config <file>`.

## Repository layout

- `bin/` — `minimc` executable, command registration, CLI options, and subcommands
- `libs/model/` — intermediate representation, ISA descriptions, analyses, and transformations
- `libs/loaders/` — LLVM, MiniMC, and Whiley front ends
- `libs/cpa/` — configurable program analyses and program state implementations
- `libs/algorithms/` — reachability search and test-case generation
- `libs/vm/` — virtual-machine interfaces
- `libs/values/` — concrete, symbolic, and path-formula values
- `libs/simulator/` — interactive command and execution support
- `libs/smt/` — SMT solver abstractions
- `libs/support/`, `libs/host/`, `libs/io/` — diagnostics, process support, and I/O
- `libs/storage/` — value and state storage support
- `tests/` — coded tests and program-based integration fixtures
- `dependencies/` — CMake dependency discovery and FetchContent declarations
- `package/` — CPack and runtime library-path configuration

## Input loaders

The generic loader tries the registered input loaders. Supported front ends
include:

- **LLVM IR** — LLVM files and IR text
- **MiniMC (`.mmc`)** — MiniMC's own textual model format
- **Whiley** — Whiley source through the Whiley loader

Supported behavior varies by loader and instruction. LLVM is not a guarantee
that every LLVM IR construct is implemented; check the LLVM loader and model
ISA for the subset used by a program.

## Program linking

`ProgramLinker` combines multiple loaded programs while:

- Requiring fully qualified function names to be unique
- Rejecting unresolved or mismatched external functions
- Remapping heap and function identities
- Keeping heap-memory provenance distinct across linked inputs
- Returning structured `LinkError` values instead of modifying inputs

The linker does not own the supplied programs, so their `Program` objects must
remain alive for as long as the linker is used.

Heap pointers encode memory provenance and distinguish allocations belonging
to different linked programs. Pointer provenance does not change the memory
operand of a load or store: an instruction still operates on the memory selected
by the operand, and pointers from another memory space are not valid there.

## ISA development

Instruction definitions are declarative and live in
`libs/model/isa/opcodes.yaml`. CMake regenerates declarations, constructors,
expressions, and type-checker sources using the Python scripts and Jinja
templates under `libs/model/isa/`.

Do not edit generated files under build output or generated model headers by
hand.

When adding an instruction:

1. Add its opcode, operands, type constraints, and flags to `opcodes.yaml`.
2. Rebuild to run `isa2cpp.py` and `typecheckgen.py`.
3. Implement execution semantics in the applicable VM/value domains.
4. Add loader lowering when an input format should produce the instruction.
5. Add focused type-checking, execution, and loader/program tests.

## Adding a loader or command

Loader implementations inherit the loader interfaces in
`libs/loaders/include/minimc/loaders/loader.hpp` and register through the
loader CMake targets.

CLI subcommands inherit `Command` and use `CommandRegistrar` in `bin/plugin.hpp`.
Add the subcommand implementation to `bin/CMakeLists.txt`, define its options
through `addOptions`, and implement `runCommand`.

## Packaging

Build the package target used by CI:

```sh
cmake --build build --target package
```

The generated archive is written into `build/` as a `.zip` package.
