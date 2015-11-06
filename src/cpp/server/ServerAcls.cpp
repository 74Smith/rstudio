/*
 * ServerAcls.cpp
 *
 * Copyright (C) 2009-15 by RStudio, Inc.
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

#include <acls/AclsConstants.hpp>

#include "ServerAcls.hpp"

#include <server/ServerOptionsOverlay.hpp>
#include <server/ServerSessionManager.hpp>

#include <session/projects/SessionProjectSharing.hpp>

#include <core/PeriodicCommand.hpp>
#include <core/http/LocalStreamAsyncServer.hpp>
#include <core/system/Process.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace acls {

namespace {

std::string s_aclSharedSecret;

void assumeRootPriv()
{
    if (core::system::realUserIsRoot())
    {
       Error error = core::system::restorePriv();
       if (error)
       {
          LOG_ERROR(error);
       }
    }
}

void handleAclHelperResult(
          const core::system::ProcessResult& result,
          boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   if (!result.stdErr.empty())
   {
      LOG_WARNING_MESSAGE("Received error output from ACL helper binary: "+
            result.stdErr);
   }

   // pass the result back to the session
   pConnection->response().setBody(result.stdOut);
   pConnection->writeResponse();
}

void aclRequestHandler(
          boost::shared_ptr<core::http::AsyncConnection> pConnection,
          core::system::ProcessSupervisor* pSupervisor)
{
   // alias request and response
   const http::Request& request = pConnection->request();
   http::Response* pResponse = &(pConnection->response());

   FilePath aclsHelperPath = getServerPathOption(kServerAclsHelperPath);
   if (!aclsHelperPath.exists())
   {
      LOG_ERROR_MESSAGE("ACL helper binary does not exist at " +
                        aclsHelperPath.absolutePath());

      pResponse->setBody("false");
      pConnection->writeResponse();
      return;
   }

   // validate shared secret
   std::string secret = request.headerValue(kAclSharedSecretHeader);
   if (secret != s_aclSharedSecret)
   {
      LOG_WARNING_MESSAGE("Attempt to set ACLs with incorrect secret.");
      pResponse->setStatusCode(core::http::status::Unauthorized);
      pResponse->setBody("false");
      pConnection->writeResponse();
      return;
   }
   
   // let the ACL helper binary know which user is requesting the change
   std::vector<std::string> args;
   args.push_back(boost::lexical_cast<std::string>(request.remoteUid()));

   // assume root privilege after the fork (we'll drop capabilities in the
   // child process)
   core::system::ProcessOptions options;
   options.onAfterFork = assumeRootPriv;
   options.redirectStdErrToStdOut = false;

   Error error = pSupervisor->runProgram(
                     aclsHelperPath.absolutePath(),
                     args,
                     request.body(),
                     options,
                     boost::bind(handleAclHelperResult, _1, pConnection));
   if (error)
      LOG_ERROR(error);
}

bool pollProcessSupervisor(core::system::ProcessSupervisor* pSupervisor)
{
   pSupervisor->poll();
   return true;
}

void aclMain()
{
   // create the async server instance -- TODO: can we be more restrictive with
   // permissions on the socket?
   http::LocalStreamAsyncServer aclServer(
            "ACL Management",
            std::string(),
            core::system::EveryoneReadWriteMode);

   // initialize with path to our scoket
   Error error = aclServer.init(FilePath(kAclSocketPath));
   if (error)
   {
      LOG_ERROR(error);
      return;
   }

   // create a process supervisor for async execution of helper binary
   // (schedule polling for every 50ms)
   core::system::ProcessSupervisor supervisor;
   boost::posix_time::milliseconds schedulerInterval(50);
   aclServer.setScheduledCommandInterval(schedulerInterval);
   aclServer.addScheduledCommand(boost::shared_ptr<ScheduledCommand>(
      new PeriodicCommand(schedulerInterval,
                          boost::bind(pollProcessSupervisor, &supervisor),
                          false)
   ));

   // add handler for setting ACLs
   aclServer.addHandler(kAclEndpoint,
                        boost::bind(aclRequestHandler,_1, &supervisor));

   // start the server
   error = aclServer.runSingleThreaded();
   if (error)
      LOG_ERROR(error);
}

void sessionProfileFilter(core::r_util::SessionLaunchProfile* pProfile)
{
   pProfile->config.environment.push_back(
         std::make_pair(kAclSharedSecretEnvVar, s_aclSharedSecret));
}

void disableSharingFilter(core::r_util::SessionLaunchProfile* pProfile)
{
   pProfile->config.environment.push_back(
      std::make_pair<std::string>(kRStudioDisableProjectSharing, "1"));
}


} // anonymous namespace


Error initialize()
{
   if (getServerBoolOption(kServerProjectSharing) &&
       !getServerPathOption(kSharedStoragePath).empty())
   {
      // create the shared secret
      s_aclSharedSecret = core::system::generateUuid();

      // inject the shared secret into the session
      sessionManager().addSessionLaunchProfileFilter(sessionProfileFilter);

      // launch a thread to listen for ACL modification requests
      thread::safeLaunchThread(aclMain);
   }
   else
   {
      // add filter to disable project sharing
      sessionManager().addSessionLaunchProfileFilter(disableSharingFilter);
   }

   return Success();
}

} // namespace acls
} // namespace server
} // namespace rstudio
