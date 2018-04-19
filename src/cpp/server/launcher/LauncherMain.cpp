/*
 * LauncherMain.hpp
 *
 * Copyright (C) 2009-16 by RStudio, Inc.
 *
 * Unless you have received this program directly from RStudio pursuant
 * to the terms of a commercial license agreement with RStudio, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */



#include <iostream>
#include <stdio.h>

#include <boost/make_shared.hpp>

#include <core/Error.hpp>
#include <core/Log.hpp>
#include <core/ProgramStatus.hpp>

#include <core/system/System.hpp>
#include <server_core/system/PAMSession.hpp>
#include <core/system/PosixChildProcessTracker.hpp>

#include <core/r_util/RVersionsPosix.hpp>
#include <core/r_util/RSessionLaunchProfile.hpp>

#include <monitor/MonitorClient.hpp>

#include <session/SessionOptionsOverlay.hpp>
#include <session/SessionProcessConfigFilter.hpp>

#include "LauncherServer.hpp"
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

   // only assume privilege if we are not in stdin mode
   // stdin mode (used for the Job Spawner), runs this process as the session user
   // and is not privileged
   if (!options().stdinMode())
   {
      Error error = restorePriv();
      if (error)
         LOG_ERROR(error);
   }

   func();

   if (!options().stdinMode())
   {
      Error error = temporarilyDropPriv(rstudio::launcher::options().serverUser());
      if (error)
         LOG_ERROR(error);
   }
}

void onSessionExit(int exitStatus,
                   boost::shared_ptr<PAMSession> pPAM)
{
   // close the session if dictated by our options or if the session exited
   // due to SIGUSR2 (the signal we use for force-suspend)
   if ((options().pamSessionsClose() || (exitStatus == EX_FORCE)) && pPAM)
   {
      boost::function<void()> closePAM = boost::bind(&PAMSession::close, pPAM);
      executePrivileged(closePAM);
   }
}

std::vector<core::r_util::RVersion> readRVersions(bool isSpawnerSession = false)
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

   if (versions.empty() && isSpawnerSession)
   {
      // it is likely that we are running inside a container and the
      // specified versions file is not mounted or does not exist
      // scan the system for R versions and use those instead of
      // serving from the cache file

   }

   return versions;
}

Error setupSession(r_util::SessionLaunchProfile& profile,
                  const std::vector<core::r_util::RVersion>& rVersions,
                  boost::shared_ptr<PAMSession>& pPAM,
                  core::system::ProcessConfigFilter* pProcessConfigFilter)
{
   // add process config filter if we aren't in development mode
   *pProcessConfigFilter = session::processConfigFilter(rVersions,
                                                        options().projectSharingEnabled(),
                                                        options().sharedStoragePath());

   if (options().pamSessionsEnabled())
   {
      // initiate a PAM session -- create as shared_ptr so that we
      // can bind it into the child process exit handler
      pPAM.reset(new PAMSession(options().pamProfile(), false, options().pamSessionsClose()));

      // login (assume priv first)
      executePrivileged(boost::bind(&PAMSession::login, pPAM,
                                    profile.context.username, profile.password));
      if (pPAM->status() != PAM_SUCCESS)
         return systemError(pPAM->status(), ERROR_LOCATION);

      // append PAM environment to config
      for (core::system::Options::const_iterator
             it = pPAM->environment().begin();
             it != pPAM->environment().end();
             ++it)
      {
         core::system::setenv(&profile.config.environment, it->first, it->second);
      }
   }

   return Success();
}

void launchSession(r_util::SessionLaunchProfile& profile,
                        const std::vector<core::r_util::RVersion>& rVersions,
                        rstudio::core::system::ChildProcessTracker* pChildTracker)
{
   boost::shared_ptr<PAMSession> pPAM;
   core::system::ProcessConfigFilter processConfigFilter;

   Error error = setupSession(profile, rVersions, pPAM, &processConfigFilter);
   if (error)
   {
      LOG_ERROR(error);
      return;
   }

   // (in case it overrides the launch context username)
   std::string user = pPAM ? pPAM->user() : profile.context.username;

   // launch session as a child process
   PidType pid = -1;
   error = core::system::launchChildProcess(profile.executablePath,
                                            user,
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

Error launchSpawnerSession(r_util::SessionLaunchProfile& profile,
                           const std::vector<r_util::RVersion>& rVersions)
{
   boost::shared_ptr<PAMSession> pPAM;
   core::system::ProcessConfigFilter processConfigFilter;

   Error error = setupSession(profile, rVersions, pPAM, &processConfigFilter);
   if (error)
   {
      // if PAM initialization fails, continue anyway (we consider it best effort for the Job Spawner)
      LOG_ERROR(error);
   }

   // launch rsession in standalone mode and tell it to bind on all interfaces with the specified port
   // this ensures that out-of-proc rserver instances can connect to it via TCP/IP
   profile.config.args.push_back(std::make_pair("--" kVerifySignaturesSessionOption, "1"));
   profile.config.args.push_back(std::make_pair("--" kStandaloneSessionOption, "1"));
   profile.config.args.push_back(std::make_pair("--" kSpawnerSessionOption, "1"));
   profile.config.args.push_back(std::make_pair("--" kWwwAddressSessionOption, "0.0.0.0"));
   profile.config.args.push_back(std::make_pair("--" kWwwPortSessionOption, options().rsessionPort()));

   // callback address so rsessions can connect to rserver for RPC
   profile.config.args.push_back(std::make_pair("--" kRServerAddress, options().rserverAddress()));
   profile.config.args.push_back(std::make_pair("--" kRServerTcpPort, options().rserverPort()));

   // replace this executable with the session itself
   // there is no point in keeping this process around as the parent of the session
   // since the role of this Launcher process in the Job Spawning pipeline is simply
   // to properly setup the session environment

   error = core::system::runProcess(profile.executablePath, "", profile.config, processConfigFilter);

   // runProcess only returns if there is an error
   return error;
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

      // restrict core dumps (shared secret in memory)
      error = core::system::restrictCoreDumps();
      if (error)
         LOG_ERROR(error);

      // read options
      Options& options = launcher::options();
      ProgramStatus status = options.read(argc, argv);
      if ( status.exit() )
         return status.exitCode() ;

      if (!options.stdinMode())
      {
         // default mode - this launcher process runs as a service that launches all rsession processes

         // must have priv to run
         if (!core::system::realUserIsRoot())
         {
            LOG_ERROR_MESSAGE("Must run rserver-launcher as root");
            return EXIT_FAILURE;
         }

         // drop priv
         error = core::system::temporarilyDropPriv(options.serverUser());
         if (error)
            return core::system::exitFailure(error, ERROR_LOCATION);

         // create a child process tracker
         using namespace core::system;
         ChildProcessTracker childTracker;

         // setup event service
         launcher::Server server(
             boost::bind(launchSession, _1, readRVersions(), &childTracker),
             boost::bind(&ChildProcessTracker::notifySIGCHILD, &childTracker));

         // register async log handler
         monitor::initializeMonitorClient(kMonitorSocketPath,
                                          options.monitorSharedSecret(),
                                          server.ioService());
         core::system::addLogWriter(monitor::client().createLogWriter(
                                                               kProgramIdentity));

         // run single threaded HTTP server
         error = server.run();
         if (error)
            return core::system::exitFailure(error, ERROR_LOCATION);
      }
      else
      {
         // stdin mode - used when spawning sessions through the Job Spawner
         // this current Launcher executable has been launched on some node in a cluster by the Job Spawner
         // spawn the rsession process from information obtained via stdin

         // read profile json from stdin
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

         error = launchSpawnerSession(profile, readRVersions(true));
         if (error)
         {
            LOG_ERROR(error);
            return EXIT_FAILURE;
         }
      }

      return EXIT_SUCCESS;
   }
   CATCH_UNEXPECTED_EXCEPTION
   
   // if we got this far we had an unexpected exception
   return EXIT_FAILURE ;
}

