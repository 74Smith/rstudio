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


      ::SetCustomProxy("http://127.0.0.1/");


      return EXIT_SUCCESS;
   }
   CATCH_UNEXPECTED_EXCEPTION
   
   // if we got this far we had an unexpected exception
   return EXIT_FAILURE ;
}

