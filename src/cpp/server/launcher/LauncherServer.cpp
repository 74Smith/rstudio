/*
 * LauncherServer.cpp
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

#include "LauncherServer.hpp"
#include "LauncherOptions.hpp"

#include <shared_core/json/Json.hpp>
#include <core/json/JsonRpc.hpp>

#include <core/http/HeaderCookieConstantsOverlay.hpp>
#include <core/system/Environment.hpp>
#include <core/system/PosixUser.hpp>

#include <server_core/launcher/LauncherConstants.hpp>

using namespace rstudio::core;
using namespace boost::placeholders;

namespace rstudio {
namespace launcher {
namespace {

bool validateConnection(
      UidType uid,
      boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   // validate that the user ID on the other end of the socket matches
   // what we expect
   int remoteUid = pConnection->request().remoteUid();
   if (remoteUid < 0 || static_cast<UidType>(remoteUid) != uid)
   {
      return false;
   }

   // validate that the shared secret header matches the one we expect
   std::string secret = pConnection->request().headerValue(
         kLauncherSharedSecretHeader);
   if (secret != options().sharedSecret())
   {
      return false;
   }

   return true;
}

} // anonymous namespace

Server::Server(
      boost::function<core::Error(boost::shared_ptr<r_util::SessionLaunchProfile>&)> onLaunch,
      boost::function<void()> onSIGCHILD) :
        httpServer_("RStudio Launcher", std::string(), 
                    core::FileMode::USER_READ_WRITE),
        signalSet_(httpServer_.ioService(), SIGCHLD),
        onLaunch_(onLaunch),
        onSIGCHILD_(onSIGCHILD)
{
   Error error = init();
   if (error)
      LOG_ERROR(error);

   waitForSigChild();
}

void Server::handleSigChild(const boost::system::error_code& error)
{
   if (!error)
   {
      onSIGCHILD_();
   }
   else
   {
      LOG_ERROR(core::Error(error, ERROR_LOCATION));
   }

   waitForSigChild();
}

void Server::waitForSigChild()
{
   signalSet_.async_wait(
        boost::bind(&Server::handleSigChild, this,
                                    boost::asio::placeholders::error));
}

void Server::handleSessionLaunch(
               UidType serverUserUid, 
               boost::shared_ptr<core::http::AsyncConnection> ptrConnection)
{
   // validate connection
   if (!validateConnection(serverUserUid, ptrConnection))
   {
      http::Response& response = ptrConnection->response();
      response.setError(http::status::Unauthorized, "Unauthorized");
      ptrConnection->writeResponse();
      return;
   }

   // parse request
   json::Value jsonProfile;
   if (jsonProfile.parse(ptrConnection->request().body()) ||
       !jsonProfile.isObject())
   {
      json::setJsonRpcError(Error(json::errc::ParseError, ERROR_LOCATION),
            &(ptrConnection->response()));
      return;
   }

   // convert json to launch profile

   boost::shared_ptr<r_util::SessionLaunchProfile> pProfile;
   pProfile.reset(new r_util::SessionLaunchProfile(r_util::sessionLaunchProfileFromJson(jsonProfile.getObject())));


   core::Error launchError = onLaunch_(pProfile);
   if (!launchError)
      ptrConnection->response().setStatusCode(core::http::status::Ok);
   else
      ptrConnection->response().setError(launchError);

   // complete connection
   ptrConnection->writeResponse();
}

Error Server::init()
{
   Error error = httpServer_.init(FilePath(core::system::getenv(kLauncherSocketPathEnvVar)));
   if (error)
      return error;

   // find user id to validate against
   core::system::User serverUser;
   error = core::system::User::getUserFromIdentifier(options().serverUser(), serverUser);
   if (error)
      LOG_ERROR(error);

   httpServer_.addHandler(kLaunchEndpoint, boost::bind(
            &Server::handleSessionLaunch, this, serverUser.getUserId(), _1));
   return Success();
}

Error Server::run()
{
   return httpServer_.runSingleThreaded();
}

boost::asio::io_service& Server::ioService() 
{ 
   return httpServer_.ioService();
}

} // namespace rstudio
} // namespace launcher

