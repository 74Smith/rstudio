/*
 * VSCode.cpp
 *
 * Copyright (C) 2021 by RStudio, Inc.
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

#include <server/vscode/VSCode.hpp>

#include <core/system/Crypto.hpp>

#include <server/auth/ServerAuthHandler.hpp>
#include <server/auth/ServerSecureUriHandler.hpp>
#include <server/ServerSessionProxy.hpp>
#include <server/ServerUriHandlers.hpp>

#include <server_core/http/HeaderConstants.hpp>
#include <server_core/http/SecureCookie.hpp>

#include <session/SessionConstants.hpp>

#include "../ServerJobLauncher.hpp"

#include <boost/algorithm/string.hpp>

#include <shared_core/Error.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace vscode {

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
   s_options = parseOptionsFromString(vscode::options().args());
}

void parseSessionClusters()
{
   std::string clustersStr = vscode::options().sessionClusters();
   if (!clustersStr.empty())
      boost::algorithm::split(s_sessionClusters, clustersStr, boost::is_any_of(","));
}

void parseSessionsContainerImages()
{
   std::string imagesStr = vscode::options().sessionContainerImages();
   if (!imagesStr.empty())
      boost::algorithm::split(s_sessionContainerImages, imagesStr, boost::is_any_of(","));
}

void handleInvalidAuth(boost::shared_ptr<http::AsyncConnection> ptrConnection)
{
   // set the URL back to the original incoming URL before it was transformed for routing
   // this will ensure that if the user needs to sign in due to invalid auth, they are routed
   // to the correct place
   std::string originalUri = ptrConnection->request().headerValue(kSessionOriginalUri);
   const_cast<http::Request&>(ptrConnection->request()).setUri(originalUri);

   // make sure the redirect is not transformed
   ptrConnection->response().setHeader(kRStudioNoTransformRedirect, "1");

   // redirect to sign in
   auth::handler::refreshCredentialsThenContinue(ptrConnection);
}

} // anonymous namespace

core::system::Options vscodeOptions()
{
   return s_options;
}

std::vector<std::string> sessionClusters()
{
   return s_sessionClusters;
}

std::set<std::string> sessionContainerImages()
{
   return s_sessionContainerImages;
}

Error sessionPassword(const std::string& sessionId,
                      std::string* pPassword)
{
   // we generate the password by combining the session identifier with some static magic and then encrypting
   // the value using the secure-cookie-key - this makes the password strong and secure (assuming security of the key)
   // while making it simple to calculate and obviating the need to store it on disk
   std::string sessionPassword = sessionId + ":2e41d0f11a264e3996242270eefc3cf4";
   std::vector<unsigned char> data;
   std::copy(sessionPassword.begin(), sessionPassword.end(), std::back_inserter(data));

   std::string keyStr = core::http::secure_cookie::getKey();
   std::vector<unsigned char> key;
   std::copy(keyStr.begin(), keyStr.end(), std::back_inserter(key));

   std::vector<unsigned char> encrypted;
   Error error = core::system::crypto::aesEncrypt(data, key, {}, encrypted);
   if (error)
   {
      error.addProperty("description",
                        "Could not calculate VS Code session password for session " + sessionId);
      return error;
   }

   std::string encryptedPassword;
   error = core::system::crypto::base64Encode(encrypted, encryptedPassword);
   if (error)
   {
      error.addProperty("description",
                        "Could not calculate VS Code session password for session " + sessionId);
      return error;
   }

   *pPassword = encryptedPassword;
   return Success();
}

Error initialize()
{
   ProgramStatus status = vscode::options().read();
   if (status.exit())
      return systemError(boost::system::errc::protocol_error, ERROR_LOCATION);

   parseOptions();
   parseSessionClusters();
   parseSessionsContainerImages();

   if (vscode::options().enabled())
   {
      http::AsyncUriHandlerFunction authFunc = &handleInvalidAuth;
      uri_handlers::addProxyHandler("/vscode", auth::secureAsyncHttpHandler(session_proxy::proxyVSCodeRequest,
                                                                            authFunc,
                                                                            true,
                                                                            true));
   }

   return Success();
}

} // namespace vscode
} // namespace server
} // namespace rstudio
