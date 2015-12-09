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

#include <core/r_util/RVersionsPosix.hpp>
#include <core/r_util/RSessionLaunchProfile.hpp>

#include <monitor/MonitorClient.hpp>

#include <session/SessionProcessConfigFilter.hpp>

#include "EventService.hpp"
#include "LauncherOptions.hpp"

#include "launcher-config.h"

#define EX_FORCE 101 // also defined in RSession.hpp

using namespace rstudio;
using namespace rstudio::core;
using namespace rstudio::launcher;

using rstudio::core::system::PAMSession;

namespace {

const char * const kProgramIdentity = "rserver-launcher";

// utility to execute a priviliged operation
void executePrivileged(boost::function<void()> func)
{
   using namespace rstudio::core::system;
   Error error = restorePriv();
   if (error)
      LOG_ERROR(error);

   func();

   error = temporarilyDropPriv(rstudio::launcher::options().serverUser());
   if (error)
      LOG_ERROR(error);
}

void onSessionExit(int exitStatus,
                   boost::shared_ptr<PAMSession> pPAM)
{
   // close the session if dictated by our options or if the session exited
   // due to SIGUSR2 (the signal we use for force-suspend)
   if (options().pamSessionsClose() || (exitStatus == EX_FORCE))
   {
      boost::function<void()> closePAM = boost::bind(&PAMSession::close, pPAM);
      executePrivileged(closePAM);
   }
}

void handleStdInput(const std::string& input,
                    const std::vector<core::r_util::RVersion>& rVersions,
                    rstudio::core::system::ChildProcessTracker* pChildTracker)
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


   // initiate a PAM session -- create as shared_ptr so that we
   // can bind it into the child process exit handler
   boost::shared_ptr<PAMSession> pPAM =
         boost::make_shared<PAMSession>(options().pamProfile(),
                                        false,
                                        options().pamSessionsClose());

   // login (assume priv first)
   executePrivileged(boost::bind(&PAMSession::login, pPAM,
                                 profile.context.username, profile.password));
   if (pPAM->status() != PAM_SUCCESS)
      return;

   // append PAM environment to config
   for (core::system::Options::const_iterator
          it = pPAM->environment().begin();
          it != pPAM->environment().end();
          ++it)
   {
      core::system::setenv(&profile.config.environment, it->first, it->second);
   }

   // add process config filter if we aren't in development mode
   core::system::ProcessConfigFilter processConfigFilter;
   processConfigFilter = session::processConfigFilter(rVersions,
                                                options().projectSharingEnabled(),
                                                options().sharedStoragePath());

   // launch the process
   PidType pid = -1;
   Error error = core::system::launchChildProcess(
                                profile.executablePath,
                                pPAM->user(),
                                profile.config,
                                processConfigFilter,
                                &pid);
   if (error)
   {
      LOG_ERROR(error);
      return;
   }

   // track process and hookup onSessionExit handler
   pChildTracker->addProcess(pid, boost::bind(onSessionExit, _2, pPAM));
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

std::vector<core::r_util::RVersion> readRVersions()
{
   std::vector<r_util::RVersion> versions;

   FilePath versionsPath = options().rVersionsPath();
   if (!versionsPath.empty())
   {
      Error error = r_util::validatedReadRVersionsFromFile(versionsPath,
                                                           &versions);
      if (error)
         LOG_ERROR(error);
   }

   return versions;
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

      // create a child process tracker
      using namespace core::system;
      ChildProcessTracker childTracker;

      // setup event service
      launcher::EventService eventService(
          boost::bind(handleStdInput, _1, readRVersions(), &childTracker),
          boost::bind(handleStdInputClosed),
          boost::bind(&ChildProcessTracker::notifySIGCHILD, &childTracker));

      // register async log handler
      monitor::initializeMonitorClient(kMonitorSocketPath,
                                       options.monitorSharedSecret(),
                                       eventService.ioService());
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

