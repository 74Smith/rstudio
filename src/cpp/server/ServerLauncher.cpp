/*
 * ServerLauncher.cpp
 * 
 * Created by J.J. Allaire.
 * 
 * Copyright 2009 RStudio Inc. All rights reserved.
 * 
 */

#include "ServerLauncher.hpp"

#include <queue>

#include <core/Thread.hpp>

#include <core/r_util/RVersionsPosix.hpp>
#include <core/r_util/RSessionLaunchProfile.hpp>

#include <core/http/LocalStreamAsyncClient.hpp>

#include <monitor/MonitorConstants.hpp>

#include <server/ServerLicense.hpp>
#include <server/ServerProcessMonitor.hpp>
#include <server/ServerOptionsOverlay.hpp>
#include <server/ServerPasswordManager.hpp>
#include <server/ServerErrorCategory.hpp>
#include <server/ServerOptionsOverlay.hpp>

#include <server/launcher/Launcher.hpp>

#include <server/ServerSessionManager.hpp>

#include "ServerPAMAuth.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace launcher {

namespace {

class LaunchQueue : boost::noncopyable
{
private:
   LaunchQueue():
      service_(),
      client_(service_, FilePath(std::string(kLauncherSocketPath)))
   {
      service_.run();
   }

   friend LaunchQueue& launchQueue();

public:

   Error enqueSessionLaunch(const r_util::SessionLaunchProfile& profile)
   {
      // make a copy of the profile so we can modify it
      r_util::SessionLaunchProfile launchProfile = profile;

      // add credentials if necessary
      Error error = addCredentials(&launchProfile);
      if (error)
         return error;

      // write the profile as json
      using namespace r_util;
      json::Object profileJson = sessionLaunchProfileToJson(launchProfile);
      std::ostringstream ostr;
      json::write(profileJson, ostr);

      // add to queue
      launchQueue_.enque(ostr.str());

      return Success();
   }

   // called periodically while the launcher process is running -- take
   // this opportunity to deque any pending launch requests and send them
   // on to the launcher
   bool transmitLaunchRequests(core::system::ProcessOperations& process)
   {
      std::string launchRequest;
      while (launchQueue_.deque(&launchRequest))
      {
         http::Request& req = client_.request();
         req.setMethod("POST");
         req.setUri(kLaunchEndpoint);
         req.setBody(launchRequest);
         std::cerr << req << std::endl;
         LOG_WARNING_MESSAGE("launch session @ " kLaunchEndpoint);
         client_.execute(
               boost::bind(&LaunchQueue::handleLaunchResponse, this, _1),
               boost::bind(&LaunchQueue::handleLaunchError, this, _1));
      }

      return true;
   }

private:
   void handleLaunchResponse(const http::Response& response)
   {
   }

   void handleLaunchError(const Error& error)
   {
      LOG_ERROR(error);
   }

   Error addCredentials(r_util::SessionLaunchProfile* pProfile)
   {
      if (passwordManager().isActive())
      {
         // do we have a password?
         const char * pw = passwordManager().get(pProfile->context.username);
         if (pw == NULL)
            return Error(errc::AuthenticationError, ERROR_LOCATION);

         // it is still valid?
         if (!pam_auth::pamLogin(pProfile->context.username, pw))
            return Error(errc::AuthenticationError, ERROR_LOCATION);

         // okay, add it to the profile
         pProfile->password = std::string(pw);
      }

      return Success();
   }

private:
   boost::asio::io_service service_;
   http::LocalStreamAsyncClient client_;
   core::thread::ThreadsafeQueue<std::string> launchQueue_;
};

LaunchQueue& launchQueue()
{
   static LaunchQueue instance;
   return instance;
}

bool usePamSessions()
{
   return getServerBoolOption(kAuthPamSessionsEnabled) &&
          server::license::isProfessionalEdition();
}

} // anonymous namespace

Error initialize()
{
   // only use the supervisor when pam sessions are enabled
   bool pamSessionsEnabled = usePamSessions();
   if (pamSessionsEnabled)
   {
      // initialize the socket for communicating with the launcher
      // process
      http::initializeStreamDir(FilePath(std::string(kLauncherSocketPath)));

      // install a custom handler for process launching. this simply enques
      // the launch in the LaunchQueue for subsequent transmission to the
      // launcher process
      sessionManager().setSessionLaunchFunction(
         boost::bind(&LaunchQueue::enqueSessionLaunch, &launchQueue(), _1));

      // pass server-user
      std::vector<std::string> args;
      args.push_back("--server-user");
      args.push_back(server::options().serverUser());
      args.push_back("--pam-profile");
      args.push_back(server::getServerStringOption(kAuthPamSessionsProfile));
      args.push_back("--pam-sessions-close");
      args.push_back(server::getServerStringOption(kAuthPamSessionsClose));
      args.push_back("--" kServerProjectSharing);
      args.push_back(server::getServerStringOption(kServerProjectSharing));
      args.push_back("--" kSharedStoragePath);
      args.push_back(server::options().getOverlayOption(kSharedStoragePath));

      // environment
      core::system::Options environment;
      environment.push_back(std::make_pair(
                                 kMonitorSharedSecretEnvVar,
                                 server::options().monitorSharedSecret()));
      if (getServerBoolOption(kServerRVersionsMultiple))
      {
         environment.push_back(std::make_pair(
                                 kRStudioRVersionsPath,
                                 server::getServerPathOption(kRVersionsPath)
                                                             .absolutePath()));
      }

      // register the launcher executable with the process monitor
      // the onContinue callback will peridocially transmit any pending
      // launch requests to the launcher via std input)
      processMonitor().registerProcess(
        getServerPathOption(kLauncherPath),
        args,
        environment,
        true,
        boost::bind(&LaunchQueue::transmitLaunchRequests, &launchQueue(), _1));
   }

   return Success();
}

} // namespace launcher
} // namespace server
} // namespace rstudio

