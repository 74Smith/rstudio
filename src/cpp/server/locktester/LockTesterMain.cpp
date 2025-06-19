/*
 * LockTesterMain.cpp
 *
 * Copyright (C) 2022 by RStudio, PBC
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
#include <core/system/PosixSystem.hpp>
#include <core/system/Xdg.hpp>

#include <core/r_util/RUserData.hpp>

#include <boost/scope_exit.hpp>

using namespace rstudio::core;

// borrowed from SessionConstants.hpp
#define kRStudioSessionRoute "RSTUDIO_SESSION_ROUTE"

namespace {

bool isLoadBalanced()
{
   return rstudio::core::system::xdg::systemConfigFile("load-balancer").exists();
}

FileLock& testerAdvisoryLock()
{
   static boost::shared_ptr<FileLock> instance = FileLock::create(
         rstudio::core::FileLock::LOCKTYPE_ADVISORY);
   return *instance;
}

FileLock& testerLinkLock()
{
   static boost::shared_ptr<FileLock> instance = FileLock::create(
         rstudio::core::FileLock::LOCKTYPE_LINKBASED);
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

int outputHelpMessage(const std::string& programName, const std::string& unrecognizedArg = std::string())
{
   std::cout << "Posit Workbench Lock Test" << std::endl
             << std::endl
             << "Usage: " << programName << " [--verbose|-v] [lockfile]" << std::endl
             << std::endl
             << "  --verbose|-v    Generate more verbose logging" << std::endl
             << "  lockfile        Specify the path to use for the lock file" << std::endl;

   if (unrecognizedArg.empty())
   {
      return EXIT_SUCCESS;
   }

   std::cout << "Unrecognized argument: " << unrecognizedArg << std::endl;
   return EXIT_FAILURE;
}

} // anonymous namespace

int main(int argc, char * const argv[])
{
   try
   {
      rstudio::core::log::LogLevel logLevel = rstudio::core::log::LogLevel::WARN;
      std::string lockFilePathArg;

      // Collect command-line arguments
      for (int i = 1; i < argc; i++)
      {
         std::string arg = argv[i];
         if (arg == "--verbose" || arg == "-v")
         {
            logLevel = rstudio::core::log::LogLevel::DEBUG;
         }
         else if (arg == "--help" || arg == "-h")
         {
            return outputHelpMessage(argv[0]);
         }
         else if (lockFilePathArg.empty())
         {
            lockFilePathArg = arg;
         }
         else
         {
            return outputHelpMessage(argv[0], arg);
            return EXIT_FAILURE;
         }
      }

      // initialize log
      rstudio::core::log::setProgramId("locktester");
      rstudio::core::system::initializeStderrLog("locktester", logLevel);

      // ignore SIGPIPE
      Error error = rstudio::core::system::ignoreSignal(rstudio::core::system::SigPipe);
      if (error)
         LOG_ERROR(error);

      // pretend that we're a load-balanced rsession
      if (isLoadBalanced())
      {
         system::setenv(kRStudioSessionRoute, "1");
      }

      // determine path of file to test with (use a default if none specified)
      FilePath lockFilePath;
      if (!lockFilePathArg.empty())
      {
         lockFilePath = FilePath::resolveAliasedPath(
                 lockFilePathArg,
                 rstudio::core::system::userHomePath("R_USER|HOME"));
      }
      else
      {
         FilePath scratchPath = rstudio::core::system::xdg::userDataDir();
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

      // print preamble
      std::cout << "Posit Workbench Lock Test" << std::endl
                << "---------------------------" << std::endl;

      char buffer[256];
      int status = ::gethostname(buffer, 255);
      if (status == 0)
      {
         std::cout << "Host: " << buffer << std::endl;
      }
      if (FileLock::getDefaultType() == FileLock::LOCKTYPE_ADVISORY)
      {
         std::cout << "Lock type: Advisory" << std::endl;
      }
      if (FileLock::getDefaultType() == FileLock::LOCKTYPE_LINKBASED)
      {
         std::cout << "Lock type: Link-based" << std::endl;
      }
      std::cout << "User: " << rstudio::core::system::username() << std::endl;
      std::cout << "File: " << lockFilePath << std::endl;

      std::cout << std::endl;

      // attempt to acquire advisory lock
      Error advisoryError = testerAdvisoryLock().acquire(lockFilePath);
      if (advisoryError)
      {
         std::cout << "* Unable to acquire advisory lock " << std::endl << std::endl;
         if (advisoryError.getCode() != boost::system::errc::no_lock_available)
         {
            std::cout << std::endl;
            LOG_ERROR(advisoryError);
         }
      }
      else
      {
         std::cout << "* Acquired advisory lock" << std::endl;
      }

      // attempt to acquire link-based lock
      Error linkError = testerLinkLock().acquire(lockFilePath);
      if (linkError)
      {
         std::cout << "* Unable to acquire link-based lock " << std::endl << std::endl;
         if (linkError.getCode() != boost::system::errc::no_lock_available)
         {
            std::cout << std::endl;
            LOG_ERROR(linkError);
         }
      }
      else
      {
         std::cout << "* Acquired link-based lock" << std::endl;
      }

      std::cout << std::endl;

      FilePath configFile = rstudio::core::system::xdg::systemConfigFile("file-locks");

      // emit some helpful instructions
      if (advisoryError && linkError)
      {
         std::cout << "Your filesystem appears to support both advisory and link-based locks."
                   << std::endl;
      }
      else if (advisoryError && !linkError)
      {
         std::cout << "Your filesystem appears to support advisory locks." << std::endl;
         if (FileLock::getDefaultType() == FileLock::LOCKTYPE_LINKBASED)
         {
            std::cout << "However, RStudio is configured to use link-based locks. " << std::endl
                      << "Consider adding the following to " << configFile << ":" << std::endl
                      << std::endl
                      << "lock-type=advisory" << std::endl;
            return EXIT_FAILURE;
         }
      }
      else if (!advisoryError && linkError)
      {
         std::cout << "Your filesystem appears to support link-based locks." << std::endl;
         if (FileLock::getDefaultType() == FileLock::LOCKTYPE_ADVISORY)
         {
            std::cout << "However, RStudio is configured to use advisory locks. " << std::endl
                      << "Consider adding the following to " << configFile << ":" << std::endl
                      << std::endl
                      << "lock-type=linkbased" << std::endl;
            return EXIT_FAILURE;
         }
      }
      else if (!advisoryError && !linkError)
      {
         std::cout << "If this is the first node on which you are running the " << std::endl
                   << "lock tester, run it on another node now. If you see this " << std::endl
                   << "message on both nodes, your file system does not support file " << std::endl
                   << "locking."<< std::endl;

         // wait forever if we got both locks
         while(true)
            boost::this_thread::sleep(boost::posix_time::seconds(60));
      }

      // return
      return EXIT_SUCCESS;
   }
   CATCH_UNEXPECTED_EXCEPTION

   // if we got this far we had an unexpected exception
   return EXIT_FAILURE;
}

