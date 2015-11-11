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

#include <server/ServerOptionsOverlay.hpp>
#include <server/ServerSessionManager.hpp>

#include <session/projects/SessionProjectSharing.hpp>

#include <core/PeriodicCommand.hpp>
#include <core/http/LocalStreamAsyncServer.hpp>
#include <core/system/Process.hpp>

#include "ServerAcls.hpp"
#include "ServerSessionRpc.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace acls {

namespace {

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

} // anonymous namespace


Error initialize()
{
   core::system::ProcessSupervisor supervisor;
   boost::posix_time::milliseconds schedulerInterval(50);
   session_rpc::addPeriodicCommand(boost::shared_ptr<PeriodicCommand>(
      new PeriodicCommand(schedulerInterval,
                          boost::bind(pollProcessSupervisor, &supervisor),
                          false)
   ));
   session_rpc::addHandler(kAclEndpoint,
                        boost::bind(aclRequestHandler,_1, &supervisor));

   return Success();
}

} // namespace acls
} // namespace server
} // namespace rstudio
