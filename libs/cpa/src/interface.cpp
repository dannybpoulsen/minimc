#include "minimc/cpa/interface.hpp"
#include "minimc/hash/hashing.hpp"
#include "minimc/model/cfg.hpp"
#include "minimc/support/overload.hpp"


namespace MiniMC {
  namespace CPA {

    namespace {
      struct EvalStruct {
        EvalStruct (MiniMC::Model::Symbol symb, MiniMC::Model::Value_ptr p, const char* kind) : symb(symb), value(p), kind(kind) {}
        MiniMC::Model::Symbol symb;
        MiniMC::Model::Value_ptr value;
        const char* kind;
      };

      const char* regTypeName (MiniMC::Model::RegType type) {
        switch (type) {
          case MiniMC::Model::RegType::CPU:
            return "CPU";
          case MiniMC::Model::RegType::Local:
            return "Local";
          case MiniMC::Model::RegType::Meta:
            return "Meta";
          case MiniMC::Model::RegType::Persistent:
            return "Persistent";
        }
        return "?";
      }

      MiniMC::IO::ostream& outputName (MiniMC::IO::ostream& os, const EvalStruct& eval) {
        return os << eval.symb.getFullName () << " [" << eval.kind << "] ";
      }

      void outputLocations (const State& state, MiniMC::IO::ostream& os) {
        auto nbProcs = state.getLocationState ().nbOfProcesses ();
        os << "[";
        for (std::size_t i = 0; i < nbProcs; i++) {
          if (i != 0) {
            os << ",";
          }
          os << state.getLocationState ().getLocation (i).getSymbol ().getFullName () << " # ";
          os << state.getLocationState ().getLocation (i).getInfo ().getSource ();
        }
        os << "]\n";
      }

      // Values visible to a single process: CPU/Local/Meta registers and heap blocks.
      // Persistent registers are global and are collected by collectPersistentValues instead.
      std::vector<EvalStruct> collectProcessValues (const MiniMC::Model::Frame& frame) {
        std::vector<EvalStruct> values;
        for (const auto& p : frame.local_and_parent_symbols ()) {
          std::visit (MiniMC::Support::Overload{
                          [&values, &p] (const MiniMC::Model::Register_ptr& reg) {
                            if (reg->getRegType () == MiniMC::Model::RegType::Persistent)
                              return;
                            values.emplace_back (p, std::make_shared<MiniMC::Model::SymbolicConstant> (p), regTypeName (reg->getRegType ()));
                          },
                          [&values, &p] (const MiniMC::Model::HeapBlock_ptr& heap_block) {
                            auto aggr = MiniMC::Model::AggregateType::get (heap_block->size->getValue ());
                            auto constant = std::make_shared<MiniMC::Model::SymbolicConstant> (p);
                            values.emplace_back (p, std::make_shared<MiniMC::Model::LoadExpr> (
                                                        MiniMC::Model::makeRegisterValue (*heap_block->heap_register), constant, aggr),
                                                    "Heap");
                          },
                          MiniMC::Support::Ignore{}},
                      p.getUserData ());
        }
        return values;
      }

      std::vector<EvalStruct> collectPersistentValues (const MiniMC::Model::Program& prgm) {
        std::vector<EvalStruct> values;
        for (auto [symb, reg] : prgm.getRootFrame ().local_registers (MiniMC::Model::RegType::Persistent)) {
          values.emplace_back (symb, std::make_shared<MiniMC::Model::SymbolicConstant> (symb), regTypeName (reg->getRegType ()));
        }
        return values;
      }

      template <class Print>
      MiniMC::IO::ostream& outputState (const State& state, const MiniMC::Model::Program& prgm, MiniMC::IO::ostream& os, Print print) {
        outputLocations (state, os);
        auto nbProcs = state.getLocationState ().nbOfProcesses ();

        // Persistent registers are shared by all processes, so evaluating
        // them in the context of process 0 is sufficient.
        if (nbProcs > 0) {
          os << "Persistent ";
          print (collectPersistentValues (prgm), 0);
        }

        for (std::size_t p = 0; p < nbProcs; p++) {
          os << "Process " << p << " ";
          print (collectProcessValues (state.getLocationState ().getLocation (p).getInfo ().getFrame ()), p);
        }

        return os << "\n";
      }
    } // namespace

    MiniMC::IO::ostream& CPAConcreteStateOutputter::output (const State& state, MiniMC::IO::ostream& os) {
      auto concretizer = state.getConcretizer (options);
      auto print = [&os, &state, &concretizer] (const std::vector<EvalStruct>& evals, std::size_t index) {
        os << "{\n";
        auto& builder = state.getBuilder ();
        for (auto& eval : evals) {
          auto symbval = builder.buildValue (index, *eval.value);
          outputName (os, eval) << *concretizer->evaluate (*symbval) << "\n";
        }
        os << "}\n";
      };
      return outputState (state, prgm, os, print);
    }

    MiniMC::IO::ostream& CPAStateOutputter::output (const State& state, MiniMC::IO::ostream& os) {
      auto print = [&os, &state] (const std::vector<EvalStruct>& evals, std::size_t index) {
        os << "{\n";
        auto& builder = state.getBuilder ();
        for (auto& eval : evals) {
          auto symbval = builder.buildValue (index, *eval.value);
          MiniMC::IO::str_ostream stringstream;
          stringstream << *symbval;
          auto str = stringstream.str ();
          outputName (os, eval) << ((str.length () <= 20) ? str : std::string{"TOO LARGE"}) << "\n";
        }
        os << "}\n";
      };
      return outputState (state, prgm, os, print);
    }

  } // namespace CPA
} // namespace MiniMC
