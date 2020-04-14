/*
 * ServerAcls.cpp
 *
 * Copyright (C) 2009-15 by RStudio, PBC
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
#include <session/SessionOptions.hpp>

#include <core/json/JsonRpc.hpp>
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

// supervisor for ACL helper process
core::system::ProcessSupervisor& supervisor()
{
   static core::system::ProcessSupervisor supervisor;
   return supervisor;
}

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

void sendAclRequestError(
          boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   // indicate that we didn't fulfill the request
   json::Object result;
   result[kAclResultSucceeded] = false;

   // write result into the request
   std::ostringstream oss;
   result.write(oss);
   pConnection->response().setBody(oss.str());

   pConnection->writeResponse();
}

void aclRequestHandler(
          boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   // alias request and response
   const http::Request& request = pConnection->request();

   FilePath aclsHelperPath = getServerPathOption(kServerAclsHelperPath);
   if (!aclsHelperPath.exists())
   {
      LOG_ERROR_MESSAGE("ACL helper binary does not exist at " +
                        aclsHelperPath.getAbsolutePath());

      sendAclRequestError(pConnection);
      return;
   }

   // get requesting userid
   json::Value value;
   if (value.parse(request.body()) ||
       !value.isObject())
   {
      LOG_ERROR_MESSAGE("ACL request ill-formed: " + request.body());

      sendAclRequestError(pConnection);
      return;
   }

   int uid;
   const json::Object& requestObject = value.getObject();

   Error error = json::readObject(requestObject, kAclRequestUid, &uid);
   if (error)
   {
      LOG_ERROR(error);

      sendAclRequestError(pConnection);
      return;
   }

   // let the ACL helper binary know which user is requesting the change
   std::vector<std::string> args;
   args.push_back(boost::lexical_cast<std::string>(uid));

   FilePath sharingRootDir = getServerPathOption(kServerProjectSharingRootDir);
   if (!sharingRootDir.exists())
   {
      LOG_WARNING_MESSAGE(kServerProjectSharingRootDir " does not exist at " +
                          sharingRootDir.getAbsolutePath() + ", ignored");
   }
   else
   {
      args.push_back(sharingRootDir.getAbsolutePath());
   }

   // assume root privilege after the fork (we'll drop capabilities in the
   // child process)
   core::system::ProcessOptions options;
   options.onAfterFork = assumeRootPriv;
   options.redirectStdErrToStdOut = false;

   error = supervisor().runProgram(
            aclsHelperPath.getAbsolutePath(),
            args,
            request.body(),
            options,
            boost::bind(handleAclHelperResult, _1, pConnection));
   if (error)
      LOG_ERROR(error);
}

bool pollProcessSupervisor()
{
   supervisor().poll();
   return true;
}

} // anonymous namespace


Error initialize()
{
   boost::posix_time::milliseconds schedulerInterval(kSessionRpcCmdPeriodMs);
   session_rpc::addPeriodicCommand(boost::shared_ptr<PeriodicCommand>(
      new PeriodicCommand(schedulerInterval,
                          pollProcessSupervisor,
                          false)));
   session_rpc::addHandler(kAclEndpoint, boost::bind(&aclRequestHandler, _2));

   return Success();
}

} // namespace acls
} // namespace server
} // namespace rstudio
