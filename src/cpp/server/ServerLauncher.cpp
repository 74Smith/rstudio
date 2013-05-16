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

#include <core/r_util/RSessionLaunchProfile.hpp>

#include <server/ServerProcessMonitor.hpp>
#include <server/ServerOptionsOverlay.hpp>

#include "ServerSessionProxy.hpp"
#include "ServerSessionManager.hpp"

using namespace core;

namespace server {
namespace launcher {

namespace {

class LaunchQueue : boost::noncopyable
{
private:
   LaunchQueue() {}
   friend LaunchQueue& launchQueue();

public:

   Error enqueSessionLaunch(const r_util::SessionLaunchProfile& profile)
   {
      // write the profile as json
      json::Object profileJson = r_util::sessionLaunchProfileToJson(profile);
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
         process.writeToStdin(launchRequest + "\n", false);

      return true;
   }

private:
   core::thread::ThreadsafeQueue<std::string> launchQueue_;
};

LaunchQueue& launchQueue()
{
   static LaunchQueue instance;
   return instance;
}

} // anonymous namespace

Error initialize()
{
   // only use the supervisor when pam sessions are enabled
   bool pamSessionsEnabled = getServerBoolOption(kAuthPamSessionsEnabled);
   if (pamSessionsEnabled)
   {
      // launching sessions now requires auth -- this is so we can
      // capture the password in close proximity to when we we
      // will replay it into the pam auth pipeline
      session_proxy::setSessionLaunchRequiresAuth(true);

      // install a custom handler for process launching. this simply enques
      // the launch in the LaunchQueue for subsequent transmission to the
      // launcher process
      sessionManager().setSessionLaunchFunction(
         boost::bind(&LaunchQueue::enqueSessionLaunch, &launchQueue(), _1));

      // build argument list
      std::vector<std::string> args;
      if (!server::options().serverUser().empty())
      {
         args.push_back("--run-as-user");
         args.push_back(server::options().serverUser());
      }

      // register the launcher executable with the process monitor
      // the onContinue callback will peridocially transmit any pending
      // launch requests to the launcher via std input)
      processMonitor().registerProcess(
        getServerPathOption(kLauncherPath),
        args,
        core::system::Options(),
        true,
        boost::bind(&LaunchQueue::transmitLaunchRequests, &launchQueue(), _1));
   }

   return Success();
}

} // namespace launcher
} // namespace server

