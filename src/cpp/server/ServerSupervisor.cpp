/*
 * ServerSupervisor.cpp
 * 
 * Created by J.J. Allaire.
 * 
 * Copyright 2009 RStudio Inc. All rights reserved.
 * 
 */

#include "ServerSupervisor.hpp"

#include <queue>

#include <core/Thread.hpp>

#include <core/r_util/RSessionLaunchProfile.hpp>

#include <server/ServerProcessMonitor.hpp>
#include <server/ServerOptionsOverlay.hpp>

#include "ServerSessionProxy.hpp"
#include "ServerSessionManager.hpp"

using namespace core;

namespace server {
namespace supervisor {

namespace {

class SupervisorInputQueue : boost::noncopyable
{
private:
   SupervisorInputQueue() {}
   friend SupervisorInputQueue& supervisorInputQueue();

public:

   Error enqueSessionLaunch(const r_util::SessionLaunchProfile& profile)
   {
      // write the profile as json
      json::Object profileJson = r_util::sessionLaunchProfileToJson(profile);
      std::ostringstream ostr;
      json::write(profileJson, ostr);

      // add to queue
      inputQueue_.enque(ostr.str());

      return Success();
   }

   bool onSupervisorRunning(core::system::ProcessOperations& process)
   {
      std::string input;
      while (inputQueue_.deque(&input))
         process.writeToStdin(input + "\n", false);

      return true;
   }

private:
   core::thread::ThreadsafeQueue<std::string> inputQueue_;
};

SupervisorInputQueue& supervisorInputQueue()
{
   static SupervisorInputQueue instance;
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

      // install a custom handler for process launching
      sessionManager().setSessionLaunchFunction(
               boost::bind(&SupervisorInputQueue::enqueSessionLaunch,
                           &supervisorInputQueue(), _1));

      // callback during running for enquing input
      boost::function<bool(core::system::ProcessOperations& process)> onContinue
            = boost::bind(&SupervisorInputQueue::onSupervisorRunning,
                          &supervisorInputQueue(), _1);

      // register the supervisor executable with the process monitor
      FilePath supervisorPath = getServerPathOption(kSupervisorPath);
      std::vector<std::string> args;
      if (!server::options().serverUser().empty())
      {
         args.push_back("--run-as-user");
         args.push_back(server::options().serverUser());
      }
      processMonitor().registerProcess(supervisorPath,
                                       args,
                                       core::system::Options(),
                                       true,
                                       onContinue);
   }

   return Success();
}

} // namespace supervisor
} // namespace server

