/*
 * LockTesterMain.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */


#include <unistd.h>

#include <iostream>

#include <shared_core/Error.hpp>
#include <core/Log.hpp>
#include <shared_core/FilePath.hpp>
#include <core/FileLock.hpp>
#include <core/Thread.hpp>

#include <core/system/Environment.hpp>
#include <core/system/System.hpp>
#include <core/system/PosixUser.hpp>

#include <core/r_util/RUserData.hpp>

#include <boost/scope_exit.hpp>

using namespace rstudio::core;

// borrowed from SessionConstants.hpp
#define kRStudioSessionRoute "RSTUDIO_SESSION_ROUTE"

// borrowed from SessionOptionsOverlay.cpp
#define kLoadBalancerConfig "/etc/rstudio/load-balancer"

namespace {

bool isLoadBalanced()
{
   return FilePath(kLoadBalancerConfig).exists();
}

FileLock& testerLock()
{
   static boost::shared_ptr<FileLock> instance = FileLock::create();
   return *instance;
}

void refreshLocks()
{
   for (;;)
   {
      ::sleep(FileLock::getRefreshRate().total_seconds());
      FileLock::refresh();
   }
}

} // anonymous namespace

int main(int argc, char * const argv[]) 
{
   try
   { 
      // initialize log
      rstudio::core::log::setLogLevel(rstudio::core::log::LogLevel::WARN);
      rstudio::core::log::setProgramId("locktester");
      rstudio::core::system::initializeStderrLog("locktester", rstudio::core::log::LogLevel::WARN);

      // ignore SIGPIPE
      Error error = rstudio::core::system::ignoreSignal(rstudio::core::system::SigPipe);
      if (error)
         LOG_ERROR(error);

      // pretend that we're a load-balanced rsession
      if (isLoadBalanced())
      {
         system::setenv(kRStudioSessionRoute, "1");
      }

      // determine user directories
      r_util::UserDirectories userDirs = r_util::userDirectories(
                                                   r_util::SessionTypeServer);

      // determine path of file to test with (use a default if none specified)
      FilePath lockFilePath;
      if (argc > 1)
      {
         lockFilePath = FilePath::resolveAliasedPath(
                                               argv[1],
                                               FilePath(userDirs.homePath));
      }
      else
      {
         FilePath scratchPath(userDirs.scratchPath);
         Error error = scratchPath.ensureDirectory();
         if (error)
         {
            LOG_ERROR(error);
            return EXIT_FAILURE;
         }
         lockFilePath = scratchPath.completeChildPath("locktester_file");
      }
      
      // initialize locks
      FileLock::initialize();
      thread::safeLaunchThread(refreshLocks);
      int dummy;
      BOOST_SCOPE_EXIT( (dummy) )
      {
         FileLock::cleanUp();
      }
      BOOST_SCOPE_EXIT_END

      // attempt to acquire lock
      std::cerr << std::endl;
      error = testerLock().acquire(lockFilePath);
      if (!error)
      {
         std::cerr << "*** File Lock Acquired ***" << std::endl << std::endl;

         // wait forever
         while(true)
            boost::this_thread::sleep(boost::posix_time::seconds(60));

         // return
         return EXIT_SUCCESS;
      }
      else
      {
         std::cerr << "Unable to Acquire File Lock" << std::endl << std::endl;
         if (error.getCode() != boost::system::errc::no_lock_available)
         {
            std::cerr << std::endl;
            LOG_ERROR(error);
         }

         return EXIT_FAILURE;
      }
   }
   CATCH_UNEXPECTED_EXCEPTION
   
   // if we got this far we had an unexpected exception
   return EXIT_FAILURE ;
}

