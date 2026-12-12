# MiniMC

MiniMC is a model-checking tool for analyzing program behavior and reachability. It loads programs into an intermediate representation and provides concrete and symbolic program analyses. The `mc` subcommand checks reachability of assertion violations; its `--mc.symbolic` option selects symbolic analysis.

The C++23 project includes input front ends for MiniMC's own format, LLVM, and Whiley, plus program modeling, configurable analyses (CPAs), reachability algorithms, a simulator, and a virtual machine.

At the model level, `ProgramLinker` accumulates complete programs with `addProgram` and combines them with `link()`. It preserves distinct fully qualified function names, rejects duplicate fully qualified names, and remaps function and heap identities in references and entry points. Symbolic function references can resolve against any added program; numeric IDs are interpreted within their source program. Programs are referenced, not owned, and must remain alive while the linker is used. Linking does not modify its inputs; failures are returned as `LinkError`. The two-input `linkPrograms` function remains available as a convenience wrapper. Packed aggregate or memory initializers are rejected if identity remapping would require relocating references embedded in their raw bytes.

## Pointer representation and heap provenance

MiniMC pointers are packed as a segment, base, and offset. A 64-bit pointer uses 16 bits for the segment, 16 bits for the base, and 32 bits for the offset; a 32-bit pointer uses 8, 8, and 16 bits respectively. The segment identifies the pointer kind (`'D'` for stack, `'H'` for heap, `'L'` for locations, and `'F'` for functions). Heap segments also identify the memory space that owns the allocation.

The untagged `'H'` segment denotes the default memory space, ID 0. For nonzero IDs, the segment's high bit marks a provenance-tagged heap pointer and the remaining segment bits encode the ID. Pointer32 uses IDs 1-128. Pointer64 uses IDs 1-32,640; its encoding skips segment values ending in the legacy heap marker byte (`0x48`), so tagged values remain distinct from the older 64-bit representation, where the memory-space ID occupied the upper byte and the lower byte was `'H'`. That legacy form is still recognized when decoding pointers.

When linking programs, MiniMC assigns distinct memory-space IDs to their initial heap memories and carries the corresponding ID in heap pointers. Pointer arithmetic preserves the segment and its provenance. Converting a Pointer64 with an ID above 128 to Pointer32 cannot preserve that ID; concrete conversion reports an error, while symbolic conversion produces a non-heap sentinel segment.

The memory operand on a load, store, or other memory instruction still selects the memory being operated on. Pointer provenance identifies the owning heap space; it does not redirect an operation to another memory. A pointer from a different space is not valid for the selected memory, even if its base value matches an allocation there.

The `minimc-link` executable links input files using MiniMC's command plugin system. The first file is positional; additional files are supplied as a multi-token option:

```sh
minimc-link first.mmc --link.inputs second.mmc third.mmc
```

It validates and transforms each input using the selected MiniMC options, then writes the linked program to standard output. The same `link` plugin is also available as `minimc first.mmc link --link.inputs second.mmc`.

## Configurable program analyses

MiniMC uses configurable program analyses (CPAs) to define how program states and transitions are represented and evaluated. The `mc` command supports these analysis modes:

- **Concrete** (default): executes with concrete values and enumerates nondeterministic integer choices.
- **Symbolic** (`--mc.symbolic`): represents values as symbolic expressions and uses an SMT solver to check constraints and state feasibility.
- **Probabilistic/fuzzy concrete** (`--mc.fuzz N`): samples nondeterministic integer values using a configurable sample count `N`.

These are different analysis strategies, not guarantees that every program or input behavior is fully explored; the selected mode and input model determine what is analyzed.

## Instruction support

MiniMC's intermediate model includes operations for:

- Integer arithmetic, bitwise operations, shifts, and signed/unsigned comparisons.
- Integer, Boolean, and pointer casts, plus pointer arithmetic.
- Memory loads and stores, allocation and freeing, and pointer validity checks.
- Aggregate value insertion and extraction.
- Function calls and returns, along with assertions and assumptions used to express properties and constrain execution.

These are the model-level operation categories; they do not imply support for every instruction in LLVM IR. The supported input subset depends on the selected loader.

## Adding an instruction

When extending the instruction set:

1. Add the instruction's declarative definition to `libs/model/isa/opcodes.yaml`, following a nearby entry. Specify its opcode, operands, type constraints, and any relevant size constraints or flags. Some pseudo-instructions can be expressed in terms of existing operations with `template_construction`.
2. Keep generated headers and sources out of hand edits. CMake runs `isa2cpp.py` and `typecheckgen.py` to generate instruction declarations, constructors, expressions, and type-checker code from `opcodes.yaml` and the templates under `libs/model/isa/templates/`.
3. Implement execution semantics for the applicable value domains and VM operations (including concrete and symbolic domains when supported); ISA generation supplies declarations and type checking, not necessarily execution behavior.
4. Update any relevant loader mappings so input instructions lower to the new model instruction. For LLVM, use the mapping in `libs/loaders/llvm/`; MiniMC's own input parser consumes the model opcode names.
5. Add focused tests for type checking and execution, plus loader/program integration tests where applicable; then build and run the relevant CTest tests.

## Build

Configure and build with CMake:

```sh
cmake -S . -B build
cmake --build build
```

Some dependencies are fetched by CMake when not available locally. LLVM, Flex, Bison, and Boost.Program_options are used by project components; a compatible C++23 compiler and CMake are required.

## Tests

Run the configured test suite with CTest:

```sh
ctest --test-dir build --output-on-failure
```

## Usage

The command-line tool accepts an input file followed by a subcommand:

```text
minimc [OPTIONS] INPUT SUBCOMMAND
```

For symbolic reachability analysis, select the `mc` command and enable its symbolic option:

```sh
minimc [loader options] program.mc mc --mc.symbolic
```

The exact loader options and accepted input formats depend on the selected input. See `minimc --help` for available options and subcommands.

## Repository layout

- `bin/` — command-line executable and related tools.
- `libs/model/` — program intermediate representation and transformations.
- `libs/loaders/` — program input front ends.
- `libs/cpa/` and `libs/algorithms/` — analyses and reachability algorithms.
- `libs/simulator/` and `libs/vm/` — simulation and execution components.
- `tests/` — coded and program-based tests.
