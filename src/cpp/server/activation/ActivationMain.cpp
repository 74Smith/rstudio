/*
 * ActivationMain.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#include <iostream>

#include <core/Error.hpp>
#include <core/Log.hpp>
#include <core/FilePath.hpp>

#include <core/system/System.hpp>
#include <core/ProgramStatus.hpp>

#include "ActivationOptions.hpp"
#include "ActivationCommands.hpp"

using namespace core;

namespace {

bool verifyArgumentProvided(const std::string& name)
{
   if (activation::options().argument().empty())
   {
      std::cerr << "'" << name << "' argument required for "
                << activation::options().command() << " command"
                << std::endl;
      return false;
   }
   else
   {
      return true;
   }
}

} // anonymous namespace

int main(int argc, char * const argv[]) 
{
   try
   {       
      // initialize log based on executable name
      FilePath exePath;
      Error error = core::system::executablePath(argc, argv, &exePath);
      if (error)
      {
         std::cerr << error << std::endl;
         return EXIT_FAILURE;
      }
      initializeSystemLog(exePath.stem(), core::system::kLogLevelWarning);

      // ignore SIGPIPE
      error = core::system::ignoreSignal(core::system::SigPipe);
      if (error)
         LOG_ERROR(error);

      // read program options
      activation::Options& options = activation::options();
      core::ProgramStatus status = options.read(argc, argv);
      if ( status.exit() )
         return status.exitCode() ;

      // set proxy if requested
      if (!options.proxy().empty())
         activation::setProxy(options.proxy());


      if (options.command() == "initialize")
      {
         return activation::initialize();
      }
      else if (options.command() == "status")
      {
         return activation::status();
      }
      else if (options.command() == "extend-evaluation")
      {
         if (verifyArgumentProvided("key"))
            return activation::extendEvaluation(options.argument());
         else
            return EXIT_FAILURE;
      }
      else if (options.command() == "activate")
      {
         if (verifyArgumentProvided("key"))
            return activation::activate(options.argument());
         else
            return EXIT_FAILURE;
      }
      else if (options.command() == "activate-offline-request")
      {
         if (verifyArgumentProvided("key"))
            return activation::activateOfflineRequest(options.argument());
         else
            return EXIT_FAILURE;
      }
      else if (options.command() == "activate-offline")
      {
         if (verifyArgumentProvided("file"))
            return activation::activateOffline(options.argument());
         else
            return EXIT_FAILURE;
      }
      else if (options.command() == "deactivate")
      {
         return activation::deactivate();
      }
      else if (options.command() == "deactivate-offline")
      {
         return activation::deactivateOffline();
      }
      else
      {
         std::cerr
               << "Unrecognized command '" << options.command() << "' ("
               << "valid commands are initialize, status, extend-evaluation, "
               << "activate, activate-offline-request, activate-offline, "
               << "deactivate, and deactivate-offline)"
               << std::endl;
         return EXIT_FAILURE;
      }
   }
   CATCH_UNEXPECTED_EXCEPTION
   
   // if we got this far we had an unexpected exception
   return EXIT_FAILURE ;
}

