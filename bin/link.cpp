#include "minimc/model/linker.hpp"
#include "minimc/model/output.hpp"
#include "minimc/support/feedback.hpp"
#include "minimc/loaders/loader.hpp"
#include "minimc/host/host.hpp"
#include "plugin.hpp"
#include "program_processing.hpp"

#include <boost/program_options.hpp>

#include <deque>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

class FileNameNamer : public MiniMC::Loaders::RootFrameNamerStrategy {
public:
  std::string selectName(std::string s) override {
    return s;
  } ;
    
};

class LinkCommand : public Command {
public:
  void addOptions(boost::program_options::options_description& options) override {
    boost::program_options::options_description desc("Link Options");
    
    desc.add_options()
      ("link.inputs",
       boost::program_options::value<std::vector<std::string>>(&inputfiles)->multitoken(),
       "Additional program files to link with the input program");
    options.add (desc);
  }

  MiniMC::Host::ExitCodes runCommand(
    MiniMC::Model::Program&& program,
    MiniMC::Support::Interaction& interaction,
    const SetupOptions& options) override {
    auto& messager = interaction.getMessager();
    options.load.loader->setNamingStrategy (std::make_shared<FileNameNamer> ());
    MiniMC::Model::ProgramLinker linker;
    linker.addProgram(program);
    
    std::deque<MiniMC::Model::Program> additionalPrograms;
    for (const auto& inputfile : inputfiles) {
      std::ifstream input(inputfile);
      if (!input) {
        messager << MiniMC::Support::TError<std::string>{
          "Failed to open program: " + inputfile};
        return MiniMC::Host::ExitCodes::ConfigurationError;
      }

      auto loaded = options.load.loader->loadFromFile(inputfile, messager);
      if (!loaded) {
        messager << MiniMC::Support::TError<std::string>{
          "Failed to load program: " + inputfile};
        return MiniMC::Host::ExitCodes::ConfigurationError;
      }

      auto source = std::move(loaded.value());
      if (!checkProgram(source, messager)) {
        messager << MiniMC::Support::TError<std::string>{
          "Program validation failed: " + inputfile};
        return MiniMC::Host::ExitCodes::ConfigurationError;
      }
      additionalPrograms.emplace_back(
        transformProgram(std::move(source), options.transform, messager));
      linker.addProgram(additionalPrograms.back());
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
      return MiniMC::Host::ExitCodes::ConfigurationError;
    }

    MiniMC::Model::writeProgram(std::cout, **linked);
    return MiniMC::Host::ExitCodes::AllGood;
  }

  std::string getName() const override {
    return "link";
  }

  std::string getDescritpion() const override {
    return "Link additional programs into the input program";
  }

private:
  std::vector<std::string> inputfiles;
};

static CommandRegistrar<LinkCommand> link_reg;
