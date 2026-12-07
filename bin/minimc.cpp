#include "minimc/model/output.hpp"
#include "plugin.hpp"
#include "program_processing.hpp"
#include "minimc/support/localisation.hpp"
#include "minimc/support/feedback.hpp"
#include <boost/program_options.hpp>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>
#include <fstream>



#include "minimc/loaders/loader.hpp"
#include "minimc/io/ostream.hpp"
#include "options.hpp"

namespace po = boost::program_options;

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

int runMiniMC(int argc, char* argv[], bool linkCommand = false) {
  
  std::string input;
  std::string subcommand;
  MiniMC::Support::Messager messager = setupMessager();
      
  try {
  
    SetupOptions options;
    std::vector<std::string> link_arguments;
    std::vector<char*> link_argv;
    if (linkCommand) {
      link_arguments.reserve(static_cast<std::size_t>(argc) + 1);
      link_arguments.emplace_back(argv[0]);
      if (argc > 1) {
        link_arguments.emplace_back(argv[1]);
      }
      link_arguments.emplace_back("link");
      for (int i = 2; i < argc; ++i) {
        link_arguments.emplace_back(argv[i]);
      }
      link_argv.reserve(link_arguments.size());
      for (auto& argument : link_arguments) {
        link_argv.push_back(argument.data());
      }
      argc = static_cast<int>(link_argv.size());
      argv = link_argv.data();
    }

    bool ok = parseOptions(argc, argv, options);
    if (!ok && options.help) {
      return static_cast<int>(MiniMC::Host::ExitCodes::AllGood);
    }

    
    
    if (ok) {
      MiniMC::Support::Interactor inter = setupInteractor(options);
      
      MiniMC::Support::Interaction interact {messager,inter};
  
      // Load Program
      auto loader = options.load.loader;
      auto loadres = loader->loadFromFile (options.load.inputname,messager);
      if(loadres) {
	MiniMC::Model::Program prgm = std::move(loadres.value());
	
	if (!checkProgram(prgm, messager)) {
	  return -1;
	}
	MiniMC::Model::Program prgm2 = transformProgram (std::move(prgm),options.transform, messager);
	if (options.command) {
	  auto res = options.command->runCommand(std::move(prgm2),interact,options);
	  return static_cast<int>(res);
	}
	
	else {
	  messager << MiniMC::Support::TError<std::string> {"No subcommand selected"};
	  return static_cast<int>(MiniMC::Host::ExitCodes::ConfigurationError);
	}
      }
      else {
	messager << MiniMC::Support::TError { "Program load failed"};
	return static_cast<int>(MiniMC::Host::ExitCodes::ConfigurationError); 
  
      }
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

#ifndef MINIMC_LINK_DRIVER
int main(int argc, char* argv[]) {
  return runMiniMC(argc, argv);
}
#endif
