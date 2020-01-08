/*
 * ServerWorkbenches.cpp
 *
 * Copyright (C) 2020 by RStudio, Inc.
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

#include <server/ServerWorkbenches.hpp>

#include <server/auth/ServerAuthHandler.hpp>
#include <server/auth/ServerSecureUriHandler.hpp>
#include <server/ServerSessionProxy.hpp>
#include <server/ServerUriHandlers.hpp>

#include <server_core/http/HeaderConstants.hpp>

#include <session/SessionConstants.hpp>

#include "../ServerJobLauncher.hpp"

#include <boost/algorithm/string.hpp>

#include <shared_core/Error.hpp>

using namespace rstudio::core ;

namespace rstudio {
namespace server {
namespace workbenches {

namespace {

core::system::Options s_options;
std::vector<std::string> s_sessionClusters;
std::set<std::string> s_sessionContainerImages;

core::system::Options parseOptionsFromString(const std::string& optionsStr)
{
   core::system::Options options;

   // split options by spaces
   std::vector<std::string> args;
   boost::split(args, optionsStr, boost::is_any_of(" "));

   for (const std::string& arg : args)
   {
      options.emplace_back(arg, std::string());
   }

   return options;
}

void parseOptions()
{
   s_options = parseOptionsFromString(workbenches::options().args());
}

void parseSessionClusters()
{
   std::string clustersStr = workbenches::options().sessionClusters();
   if (!clustersStr.empty())
      boost::algorithm::split(s_sessionClusters, clustersStr, boost::is_any_of(","));
}

void parseSessionsContainerImages()
{
   std::string imagesStr = workbenches::options().sessionContainerImages();
   if (!imagesStr.empty())
      boost::algorithm::split(s_sessionContainerImages, imagesStr, boost::is_any_of(","));
}

void handleInvalidAuth(boost::shared_ptr<http::AsyncConnection> ptrConnection)
{
   // set the URL back to the original incoming URL before it was transformed for routing
   // this will ensure that if the user needs to sign in due to invalid auth, he is routed
   // to the correct place
   std::string originalUri = ptrConnection->request().headerValue(kSessionOriginalUri);
   const_cast<http::Request&>(ptrConnection->request()).setUri(originalUri);

   // make sure the redirect is not transformed
   ptrConnection->response().setHeader(kRStudioNoTransformRedirect, "1");

   // redirect to sign in
   auth::handler::refreshCredentialsThenContinue(ptrConnection);
}

} // anonymous namespace

core::system::Options workbenchOptions()
{
   return s_options;
}

std::vector<std::string> workbenchSessionClusters()
{
   return s_sessionClusters;
}

std::set<std::string> workbenchSessionContainerImages()
{
   return s_sessionContainerImages;
}

Error initialize()
{
   ProgramStatus status = workbenches::options().read();
   if (status.exit())
      return systemError(boost::system::errc::protocol_error, ERROR_LOCATION);

   parseOptions();
   parseSessionClusters();
   parseSessionsContainerImages();

   if (workbenches::options().enabled())
   {
      // for now, just hardcode vscode - will make this more generic in the future
      http::AsyncUriHandlerFunction authFunc = &handleInvalidAuth;
      uri_handlers::addProxyHandler("/vscode", auth::secureAsyncHttpHandler(session_proxy::proxyWorkbenchRequest,
                                                                            authFunc,
                                                                            true));
   }

   return Success();
}

} // namespace workbenches
} // namespace server
} // namespace rstudio
