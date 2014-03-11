/*
 * PAMSessionMain.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */


#include <iostream>
#include <stdio.h>

#include <boost/make_shared.hpp>

#include <core/Error.hpp>
#include <core/Log.hpp>
#include <core/ProgramStatus.hpp>

#include <core/system/System.hpp>
#include <core/system/PAMSession.hpp>
#include <core/system/PosixChildProcessTracker.hpp>

#include <core/r_util/RSessionLaunchProfile.hpp>

#include "PAMSessionOptions.hpp"

using namespace core;
using namespace pam_session;

using core::system::PAMSession;

namespace {

const int kAuthFailure = 2;

const char * const kProgramIdentity = "pam-session";

// utility to execute a priviliged operation
void executePrivileged(boost::function<void()> func)
{
   using namespace core::system;
   Error error = restorePriv();
   if (error)
      LOG_ERROR(error);

   func();

   error = temporarilyDropPriv(pam_session::options().serverUser());
   if (error)
      LOG_ERROR(error);
}

} // anonymous namespace


int main(int argc, char * const argv[]) 
{
   try
   { 
      // initialize log
      initializeStderrLog(kProgramIdentity, core::system::kLogLevelWarning);

      // ignore SIGPIPE
      Error error = core::system::ignoreSignal(core::system::SigPipe);
      if (error)
         LOG_ERROR(error);

      // must have priv to run
      if (!core::system::realUserIsRoot())
      {
         LOG_ERROR_MESSAGE("Must run pam-session as root");
         return EXIT_FAILURE;
      }

      // read options
      Options& options = pam_session::options();
      ProgramStatus status = options.read(argc, argv);
      if ( status.exit() )
         return status.exitCode() ;

      // drop priv
      error = core::system::temporarilyDropPriv(options.serverUser());
      if (error)
         return core::system::exitFailure(error, ERROR_LOCATION);

      // read standard input
      std::string input;
      char ch;
      while((ch = ::fgetc(stdin)) != EOF)
         input.push_back(ch);

      // parse input to json object
      json::Value inputJsonValue;
      if (!json::parse(input, &inputJsonValue))
      {
         LOG_ERROR_MESSAGE("Unable to parse input: " + input);
         return EXIT_FAILURE;
      }
      if (inputJsonValue.type() != json::ObjectType)
      {
         LOG_ERROR_MESSAGE("Input json was not a json object: " + input);
         return EXIT_FAILURE;
      }

      // convert json to launch profile
      json::Object inputJson = inputJsonValue.get_obj();
      r_util::SessionLaunchProfile profile =
                        r_util::sessionLaunchProfileFromJson(inputJson);


      // initiate a PAM session
      PAMSession pamSession(options.pamProfile(), false);

      // login (assume priv first)
      executePrivileged(boost::bind(&PAMSession::login, &pamSession,
                                    profile.username, profile.password));
      if (pamSession.status() != PAM_SUCCESS)
         return kAuthFailure;

      // append PAM environment to config
      for (core::system::Options::const_iterator
             it = pamSession.environment().begin();
             it != pamSession.environment().end();
             ++it)
      {
         core::system::setenv(&profile.config.environment,
                              it->first,
                              it->second);
      }

      // launch the process and wait for it to exit
      PidType pid = -1;
      error = core::system::launchChildProcess(profile.executablePath,
                                               pamSession.user(),
                                               profile.config,
                                               &pid);
      if (!error)
         error = core::system::waitForProcessExit(pid);

      // close the PAM session
      executePrivileged(boost::bind(&PAMSession::close, &pamSession));

      // log any error that occurred
      if (error)
      {
         LOG_ERROR(error);
         return EXIT_FAILURE;
      }
      else
      {
         return EXIT_SUCCESS;
      }
   }
   CATCH_UNEXPECTED_EXCEPTION
   
   // if we got this far we had an unexpected exception
   return EXIT_FAILURE ;
}

