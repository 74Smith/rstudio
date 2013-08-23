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

#include <limelm/TurboActivate.h>

#include "ActivationOptions.hpp"

using namespace core;

namespace {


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
         ::SetCustomProxy(options.proxy().c_str());

      if (options.command() == "initialize")
      {

      }
      else if (options.command() == "status")
      {

      }
      else if (options.command() == "activate")
      {

      }
      else if (options.command() == "activate-offline")
      {

      }
      else if (options.command() == "deactivate")
      {

      }
      else if (options.command() == "deactivate-offline")
      {

      }
      else if (options.command() == "extend-evaluation")
      {

      }
      else
      {
         std::cerr << "Unrecognized command '" << options.command() << "' ("
                   << "valid commands are status, activate, activate-offline, "
                   << "deactivate, deactivate-offline, and extend-evaluation)"
                   << std::endl;
         return EXIT_FAILURE;
      }

      return EXIT_SUCCESS;
   }
   CATCH_UNEXPECTED_EXCEPTION
   
   // if we got this far we had an unexpected exception
   return EXIT_FAILURE ;
}

