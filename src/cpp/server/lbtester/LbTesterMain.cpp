/*
 * LbTesterMain.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */


#include <shared_core/Error.hpp>
#include <core/Log.hpp>

#include <core/system/System.hpp>

// - Verify RStudio Server versions
// - Verify identical configurations
// - User-id sanity check
// - Shared storage check (per user and global)
// - File locking check

// - Sudo required on node that starts
// - Read my configuration and lock file
// - Pass to the other nodes and compare
//    - Use secure-cookie-key to sign requests
// - Report exceptions

using namespace rstudio::core;

namespace {



} // anonymous namespace

int main(int argc, char * const argv[]) 
{
   try
   { 
      // initialize log
      rstudio::core::log::setLogLevel(rstudio::core::log::LogLevel::WARN);
      rstudio::core::log::setProgramId("lbtester");
      rstudio::core::system::initializeStderrLog("lbtester", rstudio::core::log::LogLevel::WARN);

      // ignore SIGPIPE
      Error error = rstudio::core::system::ignoreSignal(rstudio::core::system::SigPipe);
      if (error)
         LOG_ERROR(error);


      return EXIT_SUCCESS;
   }
   CATCH_UNEXPECTED_EXCEPTION
   
   // if we got this far we had an unexpected exception
   return EXIT_FAILURE ;
}

