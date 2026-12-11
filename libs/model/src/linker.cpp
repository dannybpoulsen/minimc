#include "minimc/model/linker.hpp"

#include "minimc/model/instructions.hpp"

#include <limits>
#include <map>
#include <ranges>
#include <unordered_map>
#include <unordered_set>

namespace MiniMC::Model {
  namespace {
    struct SourceMap {
      std::unordered_map<std::string, Symbol> symbols;
      std::unordered_map<std::string, Register_ptr> registers;
      std::unordered_map<func_t, func_t> function_ids;
      std::unordered_map<func_t, func_t> heap_ids;
      std::unordered_map<func_t, memory_space_t> heap_memory_spaces;
    };

    struct LinkFailure {
      LinkError error;
    };

    struct ExternalFunctionInfo {
      Function_ptr function;
      Symbol symbol;
    };

    using ExternalFunctionSymbols = std::map<ExternalFunctionKey, ExternalFunctionInfo>;

    void fail(LinkErrorCode code, const std::string& symbol = {}) {
      throw LinkFailure{LinkError{code, symbol}};
    }

    bool hasIdentityChanges(const SourceMap& source) {
      const auto changed = [](const auto& mapping) {
        return std::ranges::any_of(mapping, [](const auto& entry) {
          return entry.first != entry.second;
        });
      };
      return changed(source.function_ids) || changed(source.heap_ids) ||
             std::ranges::any_of(source.heap_memory_spaces, [](const auto& entry) {
               return entry.second != 0;
             });
    }

    std::string functionName(const Function_ptr& function) {
      return function->getName();
    }

    std::string linkedFunctionName(const Function_ptr& function, std::size_t source_index) {
      const auto& name = function->getName();
      const auto delimiter = name.rfind(':');
      const auto local_name = delimiter == std::string::npos ? name : name.substr(delimiter + 1);
      return "source" + std::to_string(source_index) + "_" + local_name;
    }

    void validateFunctions(const Program& program,
                           Program& linked,
                           std::size_t source_index,
                           std::unordered_set<std::string>& names,
                           std::size_t& next_id,
                           SourceMap& source,
                           std::unordered_map<std::string, Symbol>& function_symbols,
                           ExternalFunctionSymbols& external_function_symbols) {
      for (const auto& function : program.getFunctions()) {
        const auto name = functionName(function);
        const auto& external_key = function->getExternalLinkageKey();
        if (external_key) {
          if (external_key->name.empty() || !function->getSignature().isValid()) {
            fail(LinkErrorCode::InvalidFunctionDeclaration, external_key->toString());
          }
          if (!external_function_symbols.emplace(
                *external_key, ExternalFunctionInfo{function, Symbol{}}).second) {
            fail(LinkErrorCode::DuplicateExternalFunction, external_key->toString());
          }
        } else {
          if (!names.emplace(name).second) {
            fail(LinkErrorCode::DuplicateFunction, name);
          }
        }
        if (next_id > std::numeric_limits<func_t>::max()) {
          fail(LinkErrorCode::TooManyFunctions);
        }
        if (source.function_ids.contains(function->getID())) {
          fail(LinkErrorCode::InvalidFunctionReference, name);
        }
        source.function_ids.emplace(function->getID(), static_cast<func_t>(next_id++));
        auto symbol = linked.getRootFrame().makeFresh(linkedFunctionName(function, source_index));
        source.symbols.emplace(name, symbol);
        if (external_key) {
          external_function_symbols.at(*external_key).symbol = symbol;
        } else {
          function_symbols.emplace(name, std::move(symbol));
        }
      }
    }

    template<class PointerType>
    bool remapPointer(PointerType& pointer, const SourceMap& source) {
      const auto segment = pointer.getSegment();
      const auto old_id = static_cast<func_t>(pointer.base);
      const std::unordered_map<func_t, func_t>* mapping = nullptr;

      if (segment == PointerSegments::Function || segment == PointerSegments::Location) {
        mapping = &source.function_ids;
      } else if (segment == PointerSegments::Heap) {
        mapping = &source.heap_ids;
      } else {
        return false;
      }

      const auto found = mapping->find(old_id);
      if (found == mapping->end()) {
        fail(LinkErrorCode::InvalidFunctionReference, std::to_string(old_id));
      }

      using Base = decltype(pointer.base);
      if (found->second > std::numeric_limits<Base>::max()) {
        fail(LinkErrorCode::InvalidFunctionReference, std::to_string(old_id));
      }
      pointer.base = static_cast<Base>(found->second);
      if constexpr (sizeof(decltype(pointer.segment)) > 1) {
        if (segment == PointerSegments::Heap) {
          const auto memory_space = source.heap_memory_spaces.find(old_id);
          if (memory_space == source.heap_memory_spaces.end()) {
            fail(LinkErrorCode::InvalidFunctionReference, std::to_string(old_id));
          }
          pointer.setMemorySpaceId(memory_space->second);
        }
      }
      return true;
    }

    Value_ptr remapValue(Value& value,
                         const SourceMap& source,
                         const std::unordered_map<std::string, Symbol>& function_symbols,
                         const ExternalFunctionSymbols& external_function_symbols) {
      if ((dynamic_cast<AggregateConstant*>(&value) || dynamic_cast<MemoryConstant*>(&value)) &&
          hasIdentityChanges(source)) {
        fail(LinkErrorCode::UnsupportedAggregateRelocation);
      }

      if (auto* symbolic = dynamic_cast<SymbolicConstant*>(&value)) {
        const auto symbol = symbolic->getValue();
        auto found = source.symbols.find(symbol.getFullName());
        if (found != source.symbols.end()) {
          auto replacement = SymbolicConstant::make(found->second);
          replacement->setType(symbolic->getType());
          return replacement;
        }

        const auto& data = symbol.getUserData();
        if (std::holds_alternative<Function_ptr>(data)) {
          const auto function = std::get<Function_ptr>(data);
          if (const auto& key = function->getExternalLinkageKey(); key) {
            const auto external = external_function_symbols.find(*key);
            if (external == external_function_symbols.end()) {
              fail(LinkErrorCode::UnresolvedExternalFunction, key->toString());
            }
            auto replacement = SymbolicConstant::make(external->second.symbol);
            replacement->setType(symbolic->getType());
            return replacement;
          }
          const auto target = function_symbols.find(function->getName());
          if (target != function_symbols.end()) {
            auto replacement = SymbolicConstant::make(target->second);
            replacement->setType(symbolic->getType());
            return replacement;
          }
        }
        if (std::holds_alternative<Function_ptr>(data) ||
            std::holds_alternative<Register_ptr>(data) ||
            std::holds_alternative<Location_wptr>(data) ||
            std::holds_alternative<HeapBlock_ptr>(data)) {
          fail(LinkErrorCode::InvalidFunctionReference, symbol.getFullName());
        }
      }

      if (auto* pointer = dynamic_cast<Pointer*>(&value)) {
        auto value = pointer->getValue();
        if (remapPointer(value, source)) {
          auto replacement = Pointer::make(value);
          replacement->setType(pointer->getType());
          return replacement;
        }
      }
      if (auto* pointer = dynamic_cast<Pointer32*>(&value)) {
        auto value = pointer->getValue();
        if (remapPointer(value, source)) {
          auto replacement = Pointer32::make(value);
          replacement->setType(pointer->getType());
          return replacement;
        }
      }
      return nullptr;
    }

    InstructionStream copyInstructions(const InstructionStream& instructions,
                                       const SourceMap& source,
                                       const std::unordered_map<std::string, Symbol>& function_symbols,
                                       const ExternalFunctionSymbols& external_function_symbols) {
      ReplaceFunction replace_register = [&source](Register& reg) -> Register_ptr {
        const auto found = source.registers.find(reg.getSymbol().getFullName());
        if (found == source.registers.end()) {
          fail(LinkErrorCode::InvalidFunctionReference, reg.getSymbol().getFullName());
        }
        return found->second;
      };
      ValueReplaceFunction replace_value = [&source, &function_symbols, &external_function_symbols](Value& value) {
        return remapValue(value, source, function_symbols, external_function_symbols);
      };

      std::vector<Instruction> copied;
      copied.reserve(std::ranges::distance(instructions));
      for (const auto& instruction : instructions) {
        copied.emplace_back(instruction, replace_register, replace_value);
      }
      return InstructionStream{copied};
    }

    CFA copyCFA(const Function_ptr& function,
                Frame& frame,
                SourceMap& source,
                const std::unordered_map<std::string, Symbol>& function_symbols,
                const ExternalFunctionSymbols& external_function_symbols) {
      CFA copied;
      std::unordered_map<Location_ptr, Location_ptr> locations;

      for (const auto& location : function->getCFA().getLocations()) {
        auto symbol = frame.makeFresh(location->getSymbol().getName());
        source.symbols.emplace(location->getSymbol().getFullName(), symbol);
        auto info = LocationInfo{location->getInfo().getFlags(), frame, location->getInfo().getSource()};
        locations.emplace(location, copied.makeLocation(std::move(symbol), info));
      }

      copied.setInitial(locations.at(function->getCFA().getInitialLocation()));
      for (const auto& edge : function->getCFA().getEdges()) {
        copied.makeEdge(locations.at(edge->getFrom()),
                        locations.at(edge->getTo()),
                        copyInstructions(
                          edge->getInstructions(), source, function_symbols, external_function_symbols),
                        edge->isPhi());
      }
      return copied;
    }

    void copyRootRegisters(const Program& original,
                           Program& linked,
                           SourceMap& source,
                           std::size_t source_index,
                           std::size_t& next_memory_space) {
      for (const auto& [symbol, reg] : original.getRootFrame().local_registers()) {
        auto name = "source" + std::to_string(source_index) + "_" + symbol.getName();
        auto copied = linked.getRootFrame().makeRegister(name, reg->getType(), reg->getRegType());
        if (reg->getType()->getTypeID() == TypeID::Memory) {
          if (next_memory_space > std::numeric_limits<memory_space_t>::max()) {
            fail(LinkErrorCode::TooManyMemorySpaces);
          }
          linked.setMemorySpaceId(*copied, static_cast<memory_space_t>(next_memory_space++));
        }
        source.symbols.emplace(symbol.getFullName(), copied->getSymbol());
        source.registers.emplace(symbol.getFullName(), copied);
      }
    }

    void copyHeapMap(const Program& original,
                     Program& linked,
                     SourceMap& source,
                     std::size_t& next_heap) {
      for (auto& block : original.getHeapLayout().blocks()) {
        if (next_heap > std::numeric_limits<func_t>::max()) {
          fail(LinkErrorCode::TooManyHeapBlocks);
        }
        const auto old_base = static_cast<func_t>(block.baseobj->getValue().base);
        if (!source.heap_ids.emplace(old_base, static_cast<func_t>(next_heap++)).second) {
          fail(LinkErrorCode::InvalidFunctionReference, std::to_string(old_base));
        }
        memory_space_t memory_space{0};
        if (block.heap_register) {
          const auto register_found = source.registers.find(block.heap_register->getSymbol().getFullName());
          if (register_found == source.registers.end()) {
            fail(LinkErrorCode::InvalidFunctionReference, block.heap_register->getSymbol().getFullName());
          }
          memory_space = linked.getMemorySpaceId(*register_found->second).value_or(0);
        }
        source.heap_memory_spaces.emplace(old_base, memory_space);
        auto symbol = linked.getRootFrame().makeFresh(block.getSymbol().getName());
        source.symbols.emplace(block.getSymbol().getFullName(), std::move(symbol));
      }
    }

    void copyHeap(const Program& original,
                  Program& linked,
                  const SourceMap& source,
                  const std::unordered_map<std::string, Symbol>& function_symbols,
                  const ExternalFunctionSymbols& external_function_symbols) {
      for (auto& block : original.getHeapLayout().blocks()) {
        const auto old_pointer = block.baseobj->getValue();
        const auto new_base = source.heap_ids.at(static_cast<func_t>(old_pointer.base));
        auto pointer = old_pointer;
        pointer.base = new_base;
        if constexpr (sizeof(decltype(pointer.segment)) > 1) {
          pointer.setMemorySpaceId(source.heap_memory_spaces.at(static_cast<func_t>(old_pointer.base)));
        }
        auto value = block.value
          ? remapValue(*block.value, source, function_symbols, external_function_symbols)
          : nullptr;
        if (!value) {
          value = block.value;
        }
        auto heap_register = block.heap_register;
        if (heap_register) {
          heap_register = source.registers.at(heap_register->getSymbol().getFullName());
        }
        linked.getHeapLayout().addBlock(
            source.symbols.at(block.getSymbol().getFullName()),
            pointer,
            static_cast<offset_t>(block.size->getValue()),
            heap_register,
            std::move(value));
      }
    }

    Function_ptr copyFunction(const Function_ptr& function,
                              Program& linked,
                              SourceMap& source,
                              const std::unordered_map<std::string, Symbol>& function_symbols,
                              const ExternalFunctionSymbols& external_function_symbols,
                              std::size_t& next_memory_space) {
      auto function_symbol = source.symbols.at(functionName(function));
      auto frame = linked.getRootFrame().create(function_symbol.getName());
      for (const auto& [symbol, reg] : function->getFrame().local_registers()) {
        auto copied = frame.makeRegister(symbol.getName(), reg->getType(), reg->getRegType());
        if (reg->getType()->getTypeID() == TypeID::Memory) {
          if (next_memory_space > std::numeric_limits<memory_space_t>::max()) {
            fail(LinkErrorCode::TooManyMemorySpaces);
          }
          linked.setMemorySpaceId(*copied, static_cast<memory_space_t>(next_memory_space++));
        }
        source.symbols.emplace(symbol.getFullName(), copied->getSymbol());
        source.registers.emplace(symbol.getFullName(), copied);
      }

      std::vector<Symbol> parameters;
      parameters.reserve(function->getParameters().size());
      for (const auto& parameter : function->getParameters()) {
        const auto found = source.symbols.find(parameter.getFullName());
        if (found == source.symbols.end()) {
          fail(LinkErrorCode::InvalidFunctionReference, parameter.getFullName());
        }
        parameters.push_back(found->second);
      }

      auto cfg = copyCFA(function, frame, source, function_symbols, external_function_symbols);
      return linked.addFunction(function_symbol,
                                parameters,
                                function->getReturnType(),
                                std::move(cfg),
                                function->isVarArgs(),
                                frame,
                                function->getExternalLinkageKey());
    }

    void mapExternalDeclarations(const Program& program,
                                 SourceMap& source,
                                 const ExternalFunctionSymbols& external_function_symbols,
                                 std::map<ExternalFunctionKey, FunctionSignature>& declaration_signatures) {
      for (const auto& declaration : program.getFunctionDeclarations()) {
        if (declaration.key.name.empty() || !declaration.signature.isValid()) {
          fail(LinkErrorCode::InvalidFunctionDeclaration, declaration.key.toString());
        }

        const auto definition = external_function_symbols.find(declaration.key);
        if (definition == external_function_symbols.end()) {
          fail(LinkErrorCode::UnresolvedExternalFunction, declaration.key.toString());
        }

        if (const auto [existing, inserted] =
              declaration_signatures.emplace(declaration.key, declaration.signature);
            !inserted && !existing->second.isCompatibleWith(declaration.signature)) {
          fail(LinkErrorCode::FunctionSignatureMismatch, declaration.key.toString());
        }

        if (!declaration.signature.isCompatibleWith(definition->second.function->getSignature())) {
          fail(LinkErrorCode::FunctionSignatureMismatch, declaration.key.toString());
        }

        const auto local_name = declaration.symbol.getFullName();
        const auto mapped = source.symbols.find(local_name);
        if (mapped != source.symbols.end() &&
            mapped->second.getFullName() != definition->second.symbol.getFullName()) {
          fail(LinkErrorCode::InvalidFunctionDeclaration, local_name);
        }
        source.symbols.insert_or_assign(local_name, definition->second.symbol);
      }
    }

    void copyEntryPoints(const Program& original, Program& linked, const SourceMap& source) {
      for (const auto& entry : original.getEntryPoints()) {
        if (!original.getFunction(entry)) {
          fail(LinkErrorCode::InvalidFunctionReference, entry.getFullName());
        }
        const auto found = source.symbols.find(entry.getFullName());
        if (found == source.symbols.end() ||
            !std::holds_alternative<Function_ptr>(found->second.getUserData())) {
          fail(LinkErrorCode::InvalidFunctionReference, entry.getFullName());
        }
        linked.addEntryPoint(found->second);
      }
    }

    std::expected<Program_ptr, LinkError> linkProgramSequence(const std::vector<const Program*>& programs) {
      try {
        auto linked = std::make_shared<Program>(Frame{"linked"});
        std::vector<SourceMap> source_maps(programs.size());
        std::unordered_set<std::string> function_names;
        std::unordered_map<std::string, Symbol> function_symbols;
        ExternalFunctionSymbols external_function_symbols;
        std::size_t next_function = 0;
        for (std::size_t i = 0; i < programs.size(); ++i) {
          validateFunctions(
              *programs[i],
              *linked,
              i,
              function_names,
              next_function,
              source_maps[i],
              function_symbols,
              external_function_symbols);
        }

        std::size_t next_heap = 1;
        std::size_t next_memory_space = 1;
        for (std::size_t i = 0; i < programs.size(); ++i) {
          copyRootRegisters(*programs[i], *linked, source_maps[i], i, next_memory_space);
          copyHeapMap(*programs[i], *linked, source_maps[i], next_heap);
        }

        std::map<ExternalFunctionKey, FunctionSignature> declaration_signatures;
        for (std::size_t i = 0; i < programs.size(); ++i) {
          mapExternalDeclarations(
            *programs[i], source_maps[i], external_function_symbols, declaration_signatures);
        }

        for (std::size_t i = 0; i < programs.size(); ++i) {
          for (const auto& function : programs[i]->getFunctions()) {
            copyFunction(
              function, *linked, source_maps[i], function_symbols, external_function_symbols,
              next_memory_space);
          }
        }

        for (std::size_t i = 0; i < programs.size(); ++i) {
          copyHeap(
            *programs[i], *linked, source_maps[i], function_symbols, external_function_symbols);
          copyEntryPoints(*programs[i], *linked, source_maps[i]);
        }
        return linked;
      } catch (const LinkFailure& failure) {
        return std::unexpected{failure.error};
      }
    }
  }

  ProgramLinker& ProgramLinker::addProgram(const Program& program) {
    programs.emplace_back(program);
    return *this;
  }

  std::expected<Program_ptr, LinkError> ProgramLinker::link() const {
    std::vector<const Program*> sources;
    sources.reserve(programs.size());
    for (const auto& program : programs) {
      sources.push_back(&program.get());
    }
    return linkProgramSequence(sources);
  }

  std::expected<Program_ptr, LinkError> linkPrograms(const Program& first, const Program& second) {
    return ProgramLinker{}.addProgram(first).addProgram(second).link();
  }
}
