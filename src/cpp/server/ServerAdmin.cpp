/*
 * ServerAdmin.cpp
 * 
 * Created by J.J. Allaire.
 * 
 * Copyright 2009 RStudio Inc. All rights reserved.
 * 
 */

#include <core/FilePath.hpp>
#include <core/http/AsyncConnection.hpp>
#include <core/http/LocalStreamAsyncClient.hpp>

#include <server/ServerProcessMonitor.hpp>
#include <server/ServerOptionsOverlay.hpp>
#include <server/ServerUriHandlers.hpp>
#include <server/auth/ServerValidateUser.hpp>
#include <server/auth/ServerSecureUriHandler.hpp>

#include "monitor/MonitorConstants.hpp"
#include "admin/AdminConstants.hpp"

using namespace core;

namespace server {
namespace admin {

namespace {

void proxyAdminRequest(
         const std::string& username,
         boost::shared_ptr<http::AsyncConnection> ptrConnection)
{
   // validate that user belongs to admin group
   std::string adminGroup = server::options().getOverlayOption(
                                                kAdminRequiredGroup);
   if (!auth::validateUser(username, adminGroup))
   {
      http::Response response;
      response.setError(http::status::Unauthorized, "Unauthorized");
      ptrConnection->writeResponse(response);
      return;
   }

   // create async client
   FilePath streamPath(kServerAdminSocketPath);
   boost::shared_ptr<http::LocalStreamAsyncClient> pClient(
    new http::LocalStreamAsyncClient(ptrConnection->ioService(), streamPath));

   // assign request and set extra header with username
   pClient->request().assign(ptrConnection->request());
   pClient->request().setHeader(kAdminUsernameHeader, username);

   // execute
   pClient->execute(
        boost::bind(&http::AsyncConnection::writeResponse, ptrConnection, _1),
        boost::bind(&http::AsyncConnection::writeError, ptrConnection, _1));
}


} // anonymous namespace

Error initialize()
{
   if (getServerBoolOption(kAdminEnabled))
   {
      // add uri handlers
      uri_handlers::add("/admin",
                        auth::secureAsyncHttpHandler(proxyAdminRequest, true));

      // register the admin executable with the process monitor
      std::vector<std::string> args;
      args.push_back("--" kAdminRrdPath);
      args.push_back(getServerPathOption(kMonitorRrdPath).absolutePath());
      args.push_back("--" kAdminRrdRrdToolBinary);
      args.push_back(getServerPathOption(kMonitorRrdRrdtoolBinary)
                                                            .absolutePath());
      args.push_back("--" kAdminWwwPath);
      args.push_back(getServerPathOption(kAdminWwwPath).absolutePath());
      FilePath adminPath = getServerPathOption(kAdminPath);
      processMonitor().registerProcess(adminPath,
                                       args,
                                       core::system::Options(),
                                       false);
   }
   
   return Success();
}

} // namespace admin
} // namespace server

