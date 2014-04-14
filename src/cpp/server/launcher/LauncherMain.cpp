/*
 * LauncherMain.cpp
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

#include <monitor/MonitorClient.hpp>

#include "EventService.hpp"
#include "LauncherOptions.hpp"
#include "PamSessions.hpp"

using namespace core;
using namespace launcher;

using core::system::PAMSession;

namespace {

const char * const kProgramIdentity = "rserver-launcher";

void handleStdInput(const std::string& input,
                    core::system::ChildProcessTracker* pChildTracker,
                    PamSessions* pSessions)
{
   // parse to json object
   json::Value inputJsonValue;
   if (!json::parse(input, &inputJsonValue))
   {
      LOG_ERROR_MESSAGE("Unable to parse input: " + input);
      return;
   }
   if (inputJsonValue.type() != json::ObjectType)
   {
      LOG_ERROR_MESSAGE("Input json was not a json object: " + input);
      return;
   }

   // convert json to launch profile
   json::Object inputJson = inputJsonValue.get_obj();
   r_util::SessionLaunchProfile profile =
                     r_util::sessionLaunchProfileFromJson(inputJson);


   // initiate a PAM session
   boost::shared_ptr<PAMSession> pPAM =
      pSessions->sessionForUser(profile.username, profile.password);
   if (!pPAM)
      return;

   // append PAM environment to config
   for (core::system::Options::const_iterator
          it = pPAM->environment().begin();
          it != pPAM->environment().end();
          ++it)
   {
      core::system::setenv(&profile.config.environment, it->first, it->second);
   }

   // launch the process
   PidType pid = -1;
   Error error = core::system::launchChildProcess(profile.executablePath,
                                                  pPAM->user(),
                                                  profile.config,
                                                  &pid);
   if (error)
   {
      LOG_ERROR(error);
      return;
   }

   // track process and hookup userProcessExited handler
   pChildTracker->addProcess(pid, boost::bind(&PamSessions::userProcessExited,
                                              pSessions,
                                              profile.username));
}

void handleStdInputClosed()
{
    // log this condition (as we expect it to never occur AND it could prove
    // fatal to the ability to launch sessions)
    LOG_WARNING_MESSAGE( "EOF reading from standard input. Process exiting.");

    // sleep to provide time for the write to syslogd to clear
    boost::this_thread::sleep(boost::posix_time::milliseconds(10));

    // abort so we can be restarted if necessary
    ::exit(EXIT_FAILURE);
}

} // anonymous namespace


int main(int argc, char * const argv[]) 
{
   try
   { 
      // initialize log
      initializeSystemLog(kProgramIdentity, core::system::kLogLevelWarning);

      // ignore SIGPIPE
      Error error = core::system::ignoreSignal(core::system::SigPipe);
      if (error)
         LOG_ERROR(error);

      // must have priv to run
      if (!core::system::realUserIsRoot())
      {
         LOG_ERROR_MESSAGE("Must run rserver-launcher as root");
         return EXIT_FAILURE;
      }

      // read options
      Options& options = launcher::options();
      ProgramStatus status = options.read(argc, argv);
      if ( status.exit() )
         return status.exitCode() ;

      // drop priv
      error = core::system::temporarilyDropPriv(options.serverUser());
      if (error)
         return core::system::exitFailure(error, ERROR_LOCATION);

      // create an ioservice
      boost::asio::io_service ioService;

      // create a child process tracker
      using namespace core::system;
      core::system::ChildProcessTracker childTracker;

      // create a PamSessions manager
      PamSessions pamSessions(ioService);

      // setup event service
      launcher::EventService eventService(
          ioService,
          boost::bind(handleStdInput, _1,  &childTracker, &pamSessions),
          boost::bind(handleStdInputClosed),
          boost::bind(&ChildProcessTracker::notifySIGCHILD, &childTracker));

      // register async log handler
      monitor::initializeMonitorClient(kMonitorSocketPath,
                                       options.monitorSharedSecret(),
                                       ioService);
      core::system::addLogWriter(monitor::client().createLogWriter(
                                                            kProgramIdentity));

      // run event service
      error = eventService.run();
      if (error)
         return core::system::exitFailure(error, ERROR_LOCATION);

      return EXIT_SUCCESS;
   }
   CATCH_UNEXPECTED_EXCEPTION
   
   // if we got this far we had an unexpected exception
   return EXIT_FAILURE ;
}

