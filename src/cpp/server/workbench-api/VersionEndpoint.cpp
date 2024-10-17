/*
 * VersionEndpoint.cpp
 *
 * Copyright (C) 2022 by Posit, PBC
 *
 * Unless you have received this program directly from Posit pursuant
 * to the terms of a commercial license agreement with Posit, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

#include "VersionEndpoint.hpp"
#include "WorkbenchApi.hpp"
#include "server-config.h"

#include <server/ServerUriHandlers.hpp>

#include <shared_core/json/Json.hpp>

#include "../load_balancer/LoadBalancer.hpp"

#include <server/ServerOptionsOverlay.hpp>
#include "../ServerJobLauncherRpc.hpp"
#include "../ServerJobLauncher.hpp"


#include <core/Log.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace api {

json::Object getVersionJson()
{
   std::string buildNumber = RSTUDIO_VERSION_SUFFIX;

   int prefix = buildNumber.find('+')+1;
   buildNumber = buildNumber.substr(prefix,buildNumber.size()-prefix);

   json::Object version;
   version["major"] = RSTUDIO_VERSION_MAJOR;
   version["minor"] = RSTUDIO_VERSION_MINOR;
   version["patch"] = RSTUDIO_VERSION_PATCH;
   version["build_number"] = buildNumber;
   version["release_name"] = RSTUDIO_RELEASE_NAME;
   version["build_type"] = RSTUDIO_BUILD_TYPE;
   return version;
}

namespace {

void writeVersionResponse(boost::shared_ptr<http::AsyncConnection> pConnection)
{
   json::Object responseJson;
   std::string buildNumber = RSTUDIO_VERSION_SUFFIX;

   int prefix = buildNumber.find('+')+1;
   buildNumber = buildNumber.substr(prefix,buildNumber.size()-prefix);

   responseJson["version"] = getVersionJson();

   json::Array features;
   if (load_balancer::isLoadBalanced())
      features.push_back(json::Value("load-balancing"));

   if (job_launcher::launcherSessionsEnabled(false))
   {
      std::vector<std::string> pluginTypes = job_launcher::rpc::getPluginTypes();
      for (const std::string& pluginType : pluginTypes)
         features.push_back(json::Value(pluginType));
   }

   if (getServerStringOption(kDatabricksEnabled) != "0")
      features.push_back(json::Value("databricks"));

   if (getServerBoolOption(kSslEnabled))
      features.push_back(json::Value("ssl"));

   if (getServerBoolOption(kMetricsEnabled))
      features.push_back(json::Value("metrics"));

   if (getServerBoolOption(kUserProvisioningEnabled))
      features.push_back(json::Value("user-provisioning"));
   
   if (getServerBoolOption(kServerMultiSession))
      features.push_back(json::Value("multi-session"));

   if (getServerBoolOption(kAuthOpenId))
      features.push_back(json::Value("openid"));

   if (getServerBoolOption(kAuthSaml))
      features.push_back(json::Value("saml"));

   responseJson["features"] = features;

   pConnection->response().setNoCacheHeaders();
   pConnection->response().setContentType("application/json");
   std::stringstream str;
   responseJson.writeFormatted(str);
   pConnection->response().setBody(str);
   
   pConnection->writeResponse();
}

}

void handleVersionRequest(boost::shared_ptr<http::AsyncConnection> pConnection)
{   
   std::string authUser;
   std::string requestMethod = pConnection->request().method();
   // Allow either post/json rpc or simple get for this request since there are no params
   if (requestMethod != "POST" && requestMethod != "GET")
   {
      Error error = core::Error(boost::system::errc::invalid_argument,
                  "Invalid request method: " + requestMethod, ERROR_LOCATION);
      writeErrorResponse(pConnection, error);
      return;
   }
   if (requestMethod == "POST")
   {
      json::JsonRpcRequest request;

      Error error = json::parseJsonRpcRequest(pConnection->request().body(), &request);
      json::Object params = request.kwparams;
      if (error || request.method != kMethodVersion)
         writeErrorResponse(pConnection, error);
   }
   if (!api::validateRequest(pConnection,
                             std::string() /* no specific user info */,
                             Permission::READ,
                             AccessLevel::USER,
                             false /* impersonate */,
                             true /* allow cookie */,
                             &authUser))
   {
      LOG_DEBUG_MESSAGE("Unauthorized version request: " + pConnection->request().debugInfo());

      pConnection->response().setStatusCode(http::status::Unauthorized);
      pConnection->writeResponse();
      return;
   }
   writeVersionResponse(pConnection);
}

} // namespace api
} // namespace server
} // namespace rstudio
