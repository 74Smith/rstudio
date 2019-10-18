/*
 * PAMSessionMain.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */


#include <iostream>
#include <stdio.h>

#include <boost/bind.hpp>
#include <boost/make_shared.hpp>

#include <core/CrashHandler.hpp>
#include <shared_core/Error.hpp>
#include <core/Log.hpp>
#include <core/ProgramStatus.hpp>

#include <core/system/System.hpp>
#include <core/system/Process.hpp>
#include <server_core/system/PAMSession.hpp>


#include <core/r_util/RSessionLaunchProfile.hpp>

#include "PAMSessionOptions.hpp"

using namespace rstudio::core;
using namespace rstudio::pam_session;

using rstudio::core::system::PAMSession;

namespace {

const int kAuthFailure = 70;

const char * const kProgramIdentity = "pam-session";

void permanentlyDropPriv()
{
   Error error = rstudio::core::system::restorePriv();
   if (error)
      LOG_ERROR(error);

   using namespace rstudio::pam_session;
   error = rstudio::core::system::permanentlyDropPriv(options().serverUser());
   if (error)
      LOG_ERROR(error);
}

// utility to execute a priviliged operation
void executePrivileged(boost::function<void()> func)
{
   using namespace rstudio::core::system;
   Error error = restorePriv();
   if (error)
      LOG_ERROR(error);

   func();

   error = temporarilyDropPriv(rstudio::pam_session::options().serverUser());
   if (error)
      LOG_ERROR(error);
}

void onStarted(rstudio::core::system::ProcessOperations& process,
               const std::string& stdInput)
{
   process.writeToStdin(stdInput, true);
}

void onStdout(const std::string& output)
{
   std::cout << output;
   std::cout.flush();
}

void onStderr(const std::string& output)
{
   std::cerr << output;
   std::cerr.flush();
}

void onExit(int status, int* pStatus)
{
   *pStatus = status;
}

} // anonymous namespace


int main(int argc, char * const argv[]) 
{
   try
   { 
      // initialize log
      rstudio::core::log::setLogLevel(rstudio::core::log::LogLevel::WARN);
      rstudio::core::log::setProgramId(kProgramIdentity);
      rstudio::core::system::initializeStderrLog(kProgramIdentity, rstudio::core::log::LogLevel::WARN);

      // ignore SIGPIPE
      Error error = rstudio::core::system::ignoreSignal(rstudio::core::system::SigPipe);
      if (error)
         LOG_ERROR(error);

      // catch unhandled exceptions
      error = rstudio::core::crash_handler::initialize();
      if (error)
         LOG_ERROR(error);

      // must have priv to run
      if (!rstudio::core::system::realUserIsRoot())
      {
         LOG_ERROR_MESSAGE("Must run pam-session as root");
         return EXIT_FAILURE;
      }

      // read options
      Options& options = rstudio::pam_session::options();
      ProgramStatus status = options.read(argc, argv);
      if ( status.exit() )
         return status.exitCode() ;

      // drop priv
      error = rstudio::core::system::temporarilyDropPriv(options.serverUser());
      if (error)
         return rstudio::core::system::exitFailure(error, ERROR_LOCATION);

      // read standard input
      std::string input;
      char ch;
      while((ch = ::fgetc(stdin)) != EOF)
         input.push_back(ch);

      // parse input to json object
      json::Value inputJsonValue;
      if (inputJsonValue.parse(input))
      {
         LOG_ERROR_MESSAGE("Unable to parse input: " + input);
         return EXIT_FAILURE;
      }
      if (!inputJsonValue.isObject())
      {
         LOG_ERROR_MESSAGE("Input json was not a json object: " + input);
         return EXIT_FAILURE;
      }

      // convert json to launch profile
      const json::Object& inputJson = inputJsonValue.getObject();
      r_util::SessionLaunchProfile profile =
                        r_util::sessionLaunchProfileFromJson(inputJson);


      // initiate a PAM session
      PAMSession pamSession(options.pamProfile(), false);

      // login (assume priv first)
      executePrivileged(boost::bind(&PAMSession::login, &pamSession,
                                 profile.context.username, profile.password));
      if (pamSession.status() != PAM_SUCCESS)
         return kAuthFailure;

      // append PAM environment to config
      for (rstudio::core::system::Options::const_iterator
             it = pamSession.environment().begin();
             it != pamSession.environment().end();
             ++it)
      {
         rstudio::core::system::setenv(&profile.config.environment,
                                       it->first,
                                       it->second);
      }

      // convert args to a straight array
      std::vector<std::string> args;
      for (rstudio::core::system::Options::const_iterator
             it = profile.config.args.begin();
             it != profile.config.args.end();
             ++it)
      {
         if (!it->first.empty())
            args.push_back(it->first);
         if (!it->second.empty())
            args.push_back(it->second);
      }

      // setup process options
      rstudio::core::system::ProcessOptions opts;
      opts.environment = profile.config.environment;
      opts.onAfterFork = permanentlyDropPriv;

      // setup process supervisor and callbacks
      rstudio::core::system::ProcessSupervisor supervisor;
      int exitStatus = EXIT_FAILURE;
      rstudio::core::system::ProcessCallbacks cb;
      cb.onStarted = boost::bind(onStarted, _1, profile.config.stdInput);
      cb.onStdout = boost::bind(onStdout, _2);
      cb.onStderr = boost::bind(onStderr, _2);
      cb.onExit = boost::bind(onExit, _1, &exitStatus);

      // execute the process and wait for it to terminate
      error = supervisor.runProgram(profile.executablePath,
                                    args,
                                    opts,
                                    cb);
      supervisor.wait();

      // close the PAM session
      executePrivileged(boost::bind(&PAMSession::close, &pamSession));

      // return exit status if there was no error
      if (!error)
      {
         return exitStatus;
      }
      // otherwise log the error and return failure
      else
      {
         LOG_ERROR(error);
         return EXIT_FAILURE;
      }
   }
   CATCH_UNEXPECTED_EXCEPTION
   
   // if we got this far we had an unexpected exception
   return EXIT_FAILURE ;
}

