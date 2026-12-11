#ifndef _PROGRAM__
#define _PROGRAM__

#include "minimc/model/function.hpp"

#include <optional>
#include <unordered_map>
#include <vector>

namespace MiniMC {
  namespace Model {
    struct FunctionDeclaration {
      Symbol symbol;
      ExternalFunctionKey key;
      FunctionSignature signature;
    };

      class Program  {
    public:
      Program(MiniMC::Model::Frame frame = MiniMC::Model::Frame{"prgm"}) : frame(frame)
      {}

      Program (const Program&) = delete ;
      Program (Program&&) = default;
      // Functions are internal unless an external linkage key is supplied.
      Function_ptr addFunction(MiniMC::Model::Symbol symbol,
			       const std::vector<Symbol>& params,
			       const Type_ptr retType,
			       CFA&& cfg,
			       bool varargs,
			       Frame frame,
                               std::optional<ExternalFunctionKey> external_key = std::nullopt
		) {
	functions.push_back(std::make_shared<Function>(functions.size(), symbol.getFullName(), params, retType,  std::move(cfg), *this,varargs,frame,std::move(external_key)));
	symbol.setUserData (functions.back());
	function_map.emplace(symbol, functions.back());
        return functions.back();
      }

      // Declarations have no body or function ID; the linker resolves their key.
      void declareFunction(Symbol symbol,
                           ExternalFunctionKey key,
                           FunctionSignature signature) {
        declarations.push_back(
          FunctionDeclaration{std::move(symbol), std::move(key), std::move(signature)});
      }

      Program& operator= (Program&&) = default;
      
      auto& getFunctions() const { return functions; }
      const auto& getFunctionDeclarations() const { return declarations; }

      const FunctionDeclaration* getFunctionDeclaration(const Symbol& symbol) const {
        for (const auto& declaration : declarations) {
          if (declaration.symbol == symbol) {
            return &declaration;
          }
        }
        return nullptr;
      }

      void addEntryPoint(MiniMC::Model::Symbol symb) {
        entrypoints.push_back(symb);
      }
      
      Function_ptr getFunction(MiniMC::Model::func_t id) const {
        return functions.at(id);
      }
      
      Function_ptr getFunction(const MiniMC::Model::Symbol& symb) const {
	if (std::holds_alternative<Function_ptr> (symb.getUserData ())) {
	  return std::get<Function_ptr> (symb.getUserData());
	}
	return nullptr;
      }
      
      bool functionExists(MiniMC::Model::func_t id) const {
	return static_cast<std::size_t> (id) < functions.size();
      }
      
      auto& getEntryPoints() const {
	return entrypoints;
      }
      
      HeapLayout& getHeapLayout () {return heaplayout;}
      const HeapLayout& getHeapLayout () const  {return heaplayout;}

      void setMemorySpaceId(const Register& reg, memory_space_t id) {
        memory_spaces.insert_or_assign(reg.getSymbol().getFullName(), id);
      }

      std::optional<memory_space_t> getMemorySpaceId(const Register& reg) const {
        const auto found = memory_spaces.find(reg.getSymbol().getFullName());
        if (found == memory_spaces.end()) {
          return std::nullopt;
        }
        return found->second;
      }
      
      auto& getRootFrame () {return frame;}
      auto& getRootFrame () const {return frame;}
    
    private:
      std::vector<Function_ptr> functions;
      std::vector<FunctionDeclaration> declarations;
      std::vector<Symbol> entrypoints;
      SymbolTable<Function_ptr> function_map;
      HeapLayout heaplayout;
      std::unordered_map<std::string, memory_space_t> memory_spaces;
      MiniMC::Model::Frame frame{"prgm"};
      
    };
    


  }
}

#endif
