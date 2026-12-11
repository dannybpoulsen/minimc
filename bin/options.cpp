#include "minimc/support/config.h"
#include "options.hpp"
#include "minimc/smt/smt.hpp"
#include "plugin.hpp"
#ifdef MINIMC_SYMBOLIC
#endif
#include "minimc/cpa/concrete.hpp"
#include "minimc/loaders/loader.hpp"
#include <boost/program_options.hpp>


namespace po = boost::program_options;

void printBanner(std::ostream& os) {
  os << MiniMC::Support::Version::TOOLNAME << " " << MiniMC::Support::Version::VERSION_MAJOR << "." << MiniMC::Support::Version::VERSION_MINOR << " (" << __DATE__ << ")" << std::endl;
  os << "Revision: " << MiniMC::Support::Version::GIT_HASH << std::endl;
  os << std::endl;
}

po::options_description transformOptions (SetupOptions& options) {
  po::options_description general("Transform Options");
  general.add_options()
    ("transform.loadassert", boost::program_options::bool_switch(&options.transform.loadasserts),
     "Deprecated: memory access validity checks are always enabled");
  return general;
}

template<typename ... Ts>                                                 // (7) 
struct Overload : Ts ... { 
    using Ts::operator() ...;
};

//std::unordered_map<std::string,MiniMC::Loaders::Loader_ptr > loaders;

po::options_description loadOptions (SetupOptions& options) {
  
  po::options_description general("Load Options");
  options.load.loader = std::make_shared<MiniMC::Loaders::GenericLoader> ();
  general.add_options()
    ("timeout", po::value<std::size_t>(&options.timeout), "Timeout")
    ("inputfile", po::value<std::string>(&options.load.inputname), "Input file");
    for (auto opt : options.load.loader->getOptions()) {
      std::visit (
		  Overload {
		    [&general](MiniMC::Loaders::BoolOption& t) {
		      std::stringstream str;
		      str << t.name;
		      general.add_options ()
			(str.str().c_str (),boost::program_options::bool_switch(t.value),t.description.c_str());
		    
		    },
		    [&general](auto& t){
		      std::stringstream str;
		      str <<t.name;
		      general.add_options ()
			(str.str().c_str (),boost::program_options::value(t.value),t.description.c_str());
		    },
		      
		      },
		  opt
		  );
      
      
    
    }
    //general.add (opt_arr);
    //}
  
  return general;
}



po::options_description smtOptions (SetupOptions& options) {
  po::options_description smt("SMT Options");
  auto& repo = MiniMC::Support::SMT::SMTSolverRepository::get();
  auto setSMTSolver = [&repo,&options](std::string val) {
    if (auto res = repo.getBackend(val)) { 
      options.smt.selsmt = res.value();
    }
  };

  if (repo.getSMTBackends().size()) {
    std::stringstream str;
    str << "SMT Solver\n";
    int i = 0;
    for (auto& ss : repo.getSMTBackends()) {
      str << "\t " << ss.name() << "\n";
      i++;
    }
    
    smt.add_options()("smt.solver", po::value<std::string>()->default_value("CVC4")->notifier(setSMTSolver), str.str().c_str());
  }

  
  return smt;
}

po::options_description defOptions (SetupOptions& options) {
  auto selCommand = [&options](const std::string& sel) {
    if (isCommand (sel)) {
      options.command = getRegistrar (sel);
    }
  };

  po::options_description general("hidden");
  general.add_options ()
    ("command",po::value<std::string> ()->notifier(selCommand),"Select command")
    ("positional",po::value<std::vector<std::string>>(),"Positional arguments");
  
  return general;
}


void addCommandOptions (po::options_description& general) {
  auto commands = getCommandNameAndDescr ();
  for (auto it : commands) {
    auto registrar = getRegistrar (it.first);
    registrar->addOptions(general);
  }
}

bool parseOptions(int argc, char* argv[], SetupOptions& opt)  {
  
  bool help = false;

  po::options_description options("MiniMC");
  po::options_description general("General");
  general.add_options ()
    ("config", boost::program_options::value<std::string>(), "Read configuration from config file")
    ("help", boost::program_options::bool_switch(&help), "Show help");
  
  general.add(loadOptions (opt));
  general.add(smtOptions (opt));
  general.add(transformOptions (opt));
  
  addCommandOptions (general);

  options.add(defOptions (opt));
  options.add (general);
  
  po::positional_options_description pos;
  pos.add("positional", -1);
  
  try {
    po::variables_map vm;
    po::parsed_options parsed = po::command_line_parser(argc, argv)
      .options(options)
      .positional(pos)
      .run();
    
    po::store(parsed, vm);
    po::notify(vm);

    if (vm.count("config")) {
      auto parsed = parse_config_file(vm["config"].as<std::string>().c_str(), options, true);
      po::store(parsed, vm);
      po::notify(vm);
    }

    if (vm.count("positional")) {
      auto positional = vm["positional"].as<std::vector<std::string>>();
      if (positional.size() < 2 && opt.load.inputname.empty()) {
        std::cerr << "Expected at least one input program and a subcommand" << std::endl;
        return false;
      }

      if (!positional.empty()) {
        auto command = std::move(positional.back());
        positional.pop_back();
        opt.load.inputnames = std::move(positional);
        opt.command = isCommand(command) ? getRegistrar(command) : nullptr;
      }
    }

    if (help){
      opt.help = true;
      printBanner(std::cerr);
      std::cerr << "Usage: " << MiniMC::Support::Version::TOOLNAME << " [OPTIONS] INPUT [INPUT ...] SUBCOMMAND" << std::endl;
      std::cerr << general << std::endl;
      std::cerr << "Subcommands" << std::endl;
      auto comms = getCommandNameAndDescr();
      for (auto& it : comms) {
	std::cerr << it.first << "\t" << it.second << std::endl;
      }
      
      return false;
    }

    return true;
    
  }

  
  
  catch (po::error& e) {
    std::cerr << e.what () << std::endl;
    return false;
  }
  
}
