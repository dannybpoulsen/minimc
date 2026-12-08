#ifndef _FUNCTION__
#define _FUNCTION__

#include "minimc/model/cfg.hpp"

#include <algorithm>
#include <optional>
#include <ranges>
#include <string>
#include <tuple>
#include <vector>

namespace MiniMC {
  namespace Model {

    struct ExternalFunctionKey {
      // An empty namespace denotes the default external linkage namespace.
      std::string name_space;
      std::string name;

      friend bool operator==(const ExternalFunctionKey&, const ExternalFunctionKey&) = default;
      friend bool operator<(const ExternalFunctionKey& lhs, const ExternalFunctionKey& rhs) {
        return std::tie(lhs.name_space, lhs.name) < std::tie(rhs.name_space, rhs.name);
      }

      std::string toString() const {
        return name_space.empty() ? name : name_space + "::" + name;
      }
    };

    struct FunctionSignature {
      std::vector<Type_ptr> parameters;
      Type_ptr return_type;
      bool varargs{false};

      bool isValid() const {
        return return_type &&
          std::ranges::all_of(parameters, [](const auto& type) { return static_cast<bool>(type); });
      }

      bool isCompatibleWith(const FunctionSignature& other) const {
        if (!isValid() || !other.isValid() || varargs != other.varargs ||
            parameters.size() != other.parameters.size() ||
            *return_type != *other.return_type) {
          return false;
        }
        for (std::size_t i = 0; i < parameters.size(); ++i) {
          if (*parameters[i] != *other.parameters[i]) {
            return false;
          }
        }
        return true;
      }
    };

    class Program;
    using Program_ptr = std::shared_ptr<Program>;

    class Function  {
    public:
      Function(MiniMC::Model::func_t id,
               const std::string& name,
               const std::vector<MiniMC::Model::Symbol>& params,
               const Type_ptr rtype,
               CFA&& cfa,
               Program& prgm,
               bool varargs,
               MiniMC::Model::Frame frame,
               std::optional<ExternalFunctionKey> external_key = std::nullopt) : name(name),
					     parameters(params),
					     cfa(std::move(cfa)),
                                             id(id),
                                             prgm(prgm),
                                             retType(rtype),
                                             varargs(varargs),
                                             frame(frame),
                                             external_key(std::move(external_key))

      {
	
      }
      Function (const Function&) = delete;
      Function (Function&&) = default;
      const auto& getName() const {return name;} 
      auto getParameters() const { return parameters ;}
      auto& getCFA() const { return cfa; }
      auto& getCFA()  { return cfa; }
      
      auto& getID() const { return id; }
      auto& getReturnType() const { return retType; }
      auto& getFrame () {return frame;}
      auto& getFrame () const {return frame;}
      
      Program& getPrgm() const { return prgm; }
      auto isVarArgs () const {return varargs;}
      FunctionSignature getSignature() const {
        FunctionSignature signature;
        signature.return_type = retType;
        signature.varargs = varargs;
        signature.parameters.reserve(parameters.size());
        for (const auto& parameter : parameters) {
          const auto* reg = std::get_if<Register_ptr>(&parameter.getUserData());
          signature.parameters.push_back(reg ? (*reg)->getType() : nullptr);
        }
        return signature;
      }
      const std::optional<ExternalFunctionKey>& getExternalLinkageKey() const {
        return external_key;
      }
      auto function_ptr () const {return MiniMC::Model::Pointer(MiniMC::Model::pointer64_t::makeFunctionPointer(id));}
    private:
      std::string  name;
      std::vector<Symbol> parameters;
      CFA cfa;
      MiniMC::Model::func_t id;
      Program& prgm;
      Type_ptr retType;
      bool varargs;
      MiniMC::Model::Frame frame;
      std::optional<ExternalFunctionKey> external_key;
    };


    
        
  
    
  } // namespace Model
}




#endif
