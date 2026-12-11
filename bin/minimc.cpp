#include "minimc/model/output.hpp"
#include "plugin.hpp"
#include "program_processing.hpp"
#include "minimc/support/localisation.hpp"
#include "minimc/support/feedback.hpp"
#include "minimc/loaders/loader.hpp"
#include "minimc/model/linker.hpp"

#include <boost/program_options.hpp>
#include <deque>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>
#include <fstream>



#include "minimc/loaders/loader.hpp"
#include "minimc/io/ostream.hpp"
#include "options.hpp"

namespace po = boost::program_options;

class FileNameNamer : public MiniMC::Loaders::RootFrameNamerStrategy {
public:
  std::string selectName(std::string s) override {
    return s;
  } ;
    
};


MiniMC::Support::Messager setupMessager () {
  MiniMC::Support::MessagePipelineBuilder builder;
  builder.add<MiniMC::Support::StreamHandler<MiniMC::Support::Severity::Error>> (MiniMC::IO::os_ostream::err());
  builder.add<MiniMC::Support::StreamHandler<MiniMC::Support::Severity::Warning>> (MiniMC::IO::os_ostream::err());
  builder.add<MiniMC::Support::StreamHandler<MiniMC::Support::Severity::Info>> (MiniMC::IO::os_ostream::out());
  builder.add<MiniMC::Support::ProgressStreamHandler> (MiniMC::IO::os_ostream::out());
  MiniMC::Support::MessageSink::setDefaultSink (builder.build());
  return MiniMC::Support::Messager{};
}

MiniMC::Support::Interactor setupInteractor (const SetupOptions& opt) {
  if (opt.timeout)
    MiniMC::Support::InteractionSource::setDefaultSource (std::make_shared<MiniMC::Support::InteractionTimeouter> (std::chrono::seconds{opt.timeout}));
  return MiniMC::Support::Interactor{};
      
}

int main(int argc, char* argv[]) {  
  std::string input;
  std::string subcommand;
  MiniMC::Support::Messager messager = setupMessager();
      
  try {
  
    SetupOptions options;

    bool ok = parseOptions(argc, argv, options);
    if (!ok && options.help) {
      return static_cast<int>(MiniMC::Host::ExitCodes::AllGood);
    }

    
    
    if (ok) {
      MiniMC::Support::Interactor inter = setupInteractor(options);
      
      MiniMC::Support::Interaction interact {messager,inter};

      // Load and link input programs
      auto loader = options.load.loader;
      loader->setNamingStrategy (std::make_shared<FileNameNamer> ());

      std::vector<std::string> inputfiles;
      if (!options.load.inputname.empty()) {
        inputfiles.push_back(options.load.inputname);
      }
      inputfiles.insert(inputfiles.end(),
                        options.load.inputnames.begin(),
                        options.load.inputnames.end());
      if (inputfiles.empty()) {
        messager << MiniMC::Support::TError<std::string>{"No input program selected"};
        return static_cast<int>(MiniMC::Host::ExitCodes::ConfigurationError);
      }

      MiniMC::Model::ProgramLinker linker;
      std::deque<MiniMC::Model::Program> programs;
      for (const auto& inputfile : inputfiles) {
        auto loaded = loader->loadFromFile(inputfile, messager);
        if (!loaded) {
          messager << MiniMC::Support::TError<std::string>{
            "Program load failed: " + inputfile};
          return static_cast<int>(MiniMC::Host::ExitCodes::ConfigurationError);
        }

        programs.emplace_back(std::move(loaded.value()));
        if (!checkProgram(programs.back(), messager)) {
          return -1;
        }
        linker.addProgram(programs.back());
      }

      auto linked = linker.link();
      if (!linked) {
        std::string message = "Program linking failed";
        switch (linked.error().code) {
        case MiniMC::Model::LinkErrorCode::DuplicateFunction:
          message += ": duplicate function " + linked.error().symbol;
          break;
        case MiniMC::Model::LinkErrorCode::DuplicateExternalFunction:
          message += ": duplicate external function " + linked.error().symbol;
          break;
        case MiniMC::Model::LinkErrorCode::UnresolvedExternalFunction:
          message += ": unresolved external function " + linked.error().symbol;
          break;
        case MiniMC::Model::LinkErrorCode::FunctionSignatureMismatch:
          message += ": external function signature mismatch " + linked.error().symbol;
          break;
        case MiniMC::Model::LinkErrorCode::InvalidFunctionDeclaration:
          message += ": invalid external function declaration " + linked.error().symbol;
          break;
        case MiniMC::Model::LinkErrorCode::InvalidFunctionReference:
          message += ": invalid function reference " + linked.error().symbol;
          break;
        case MiniMC::Model::LinkErrorCode::TooManyFunctions:
          message += ": too many functions";
          break;
        case MiniMC::Model::LinkErrorCode::TooManyHeapBlocks:
          message += ": too many heap blocks";
          break;
        case MiniMC::Model::LinkErrorCode::TooManyMemorySpaces:
          message += ": too many memory spaces";
          break;
        case MiniMC::Model::LinkErrorCode::UnsupportedAggregateRelocation:
          message += ": unsupported aggregate relocation";
          break;
        }
        messager << MiniMC::Support::TError<std::string>{std::move(message)};
        return static_cast<int>(MiniMC::Host::ExitCodes::ConfigurationError);
      }

      MiniMC::Model::Program prgm = std::move(**linked);
      if (!checkProgram(prgm, messager)) {
        return -1;
      }
      MiniMC::Model::Program prgm2 =
        transformProgram(std::move(prgm), options.transform, messager);
      if (options.command) {
        auto res = options.command->runCommand(std::move(prgm2), interact, options);
        return static_cast<int>(res);
      }

      messager << MiniMC::Support::TError<std::string>{"No subcommand selected"};
      return static_cast<int>(MiniMC::Host::ExitCodes::ConfigurationError);
    }
  }
  catch (MiniMC::Support::ConfigurationException& e) {
    messager << MiniMC::Support::TError { e.what ()};
    return static_cast<int>(MiniMC::Host::ExitCodes::ConfigurationError); 
  }
  catch (MiniMC::Support::Exception& e) {
    messager << MiniMC::Support::TError {e.what ()};
    return static_cast<int>(MiniMC::Host::ExitCodes::RuntimeError); 
  }

  return static_cast<int>(MiniMC::Host::ExitCodes::ConfigurationError);
}
