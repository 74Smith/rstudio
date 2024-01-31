/*
 * ServerAcls.cpp
 *
 * Copyright (C) 2022 by RStudio, PBC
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
#include <server/session/ServerSessionRpc.hpp>
#include <server/session/ServerSessionManager.hpp>

#include <session/projects/SessionProjectSharing.hpp>

#include <core/json/JsonRpc.hpp>
#include <core/PeriodicCommand.hpp>
#include <core/http/LocalStreamAsyncServer.hpp>
#include <core/system/Process.hpp>
#include <core/system/User.hpp>

#include "ServerAcls.hpp"

using namespace rstudio::core;
using namespace boost::placeholders;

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

void handleAclHelperResult(
          const core::system::ProcessResult& result,
          boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   if (!result.stdErr.empty())
   {
      LOG_WARNING_MESSAGE("Received error output from ACL helper binary: "+
            result.stdErr);
   }
   else
      LOG_DEBUG_MESSAGE("ACL helper success with output: " + result.stdOut);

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

   UidType uid;
   const json::Object& requestObject = value.getObject();

   Error error = json::readObject(requestObject, kAclRequestUid, uid);
   if (error)
   {
      LOG_ERROR(error);

      sendAclRequestError(pConnection);
      return;
   }

   LOG_DEBUG_MESSAGE("Handling acls request with username: " + pConnection->username() + " and uid: " + std::to_string(uid));
   system::User user;
   error = system::getUserFromUsername(pConnection->username(), user);
   if (error)
   {
      LOG_ERROR(error);

      sendAclRequestError(pConnection);
      return;
   }

   // Ensure this user is authorized before running the privileged rserver-acls program. rserver-acls does auth checks based
   // on the requestUid that's passed through in the json payload.
   // This test matches that uid against the trusted request's username (i.e. provided by the secure cookie or local stream uid).
   if (user.getUserId() != uid)
   {
      LOG_ERROR_MESSAGE("Acl request received by session uid: " + std::to_string(user.getUserId()) + " but payload request uid was: " + std::to_string(uid));

      sendAclRequestError(pConnection);
      return;
   }

   // let the ACL helper binary know which user is requesting the change
   std::vector<std::string> args;
   args.push_back(boost::lexical_cast<std::string>(uid));

   std::string sharingRootDir = getServerStringOption(kServerProjectSharingRootDir);
   if (!sharingRootDir.empty())
   {
      args.push_back(sharingRootDir);
   }

   core::system::ProcessOptions options;
   options.threadSafe = true;

   LOG_DEBUG_MESSAGE("Running acls helper: " + aclsHelperPath.getAbsolutePath() + " " + args[0] + " " + sharingRootDir + " body: " + request.body());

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
