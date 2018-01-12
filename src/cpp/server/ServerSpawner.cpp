/*
 * ServerSpawner.cpp
 *
 * Copyright (C) 2018 by RStudio, Inc.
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

#include <core/http/Cookie.hpp>
#include <core/http/LocalStreamAsyncClient.hpp>
#include <core/http/SecureCookie.hpp>
#include <core/http/TcpIpAsyncClient.hpp>
#include <core/SecureDictionary.hpp>
#include <core/SecureKeyFile.hpp>
#include <core/system/Crypto.hpp>
#include <core/system/FileMode.hpp>

#include <server/ServerOptionsOverlay.hpp>

#include <session/SessionConstants.hpp>

#include <impls/Job.hpp>

#include "ServerSpawner.hpp"

#define kPrivateKey "pk"

using namespace rstudio::core;
using namespace rstudio::core::system;

namespace rstudio {
namespace server {
namespace spawner {

namespace {

std::string s_publicKey;
boost::shared_ptr<secure_dictionary::SecureDictionary> s_secureDict;

Error keyFileNotFoundError(const FilePath& keyFile)
{
   return systemError(
      boost::system::errc::no_such_file_or_directory,
      "The RSA key file " + keyFile.absolutePath() + " must be "
      "provided for all servers defined as load-balancer nodes, or for this server "
      "specifically if load balancing is not in use. The keys must match. "
      "Create the private RSA key file by generating an openssl RSA key, "
      "then extract its public key and ensure "
      "that the private key is owned by root with 0600 permissions. "
      "This can be accomplished with the following commands: "
      "sudo openssl genpkey -algorithm RSA -out /etc/rstudio/rsa.pem -pkeyopt rsa_keygen_bits:2048 && "
      "sudo openssl rsa -in /etc/rstudio/rsa.pem -pubout > /etc/rstudio/rsa.pub && "
      "sudo chmod 0600 /etc/rstudio/rsa.pem",
      ERROR_LOCATION);
}

std::string createSpawnerAuthCookie(const std::string& username, const http::Request& request)
{
   http::Cookie authCookie =
         http::secure_cookie::createSecureCookie("user-id", username, request,
                                                 boost::posix_time::time_duration(1, 0, 0, 0),
                                                 "/", false);

   return authCookie.cookieHeaderValue();
}

} // anonymous namespace

Error launchSession(boost::asio::io_service& ioService,
                    r_util::SessionLaunchProfile profile,
                    const std::vector<std::string>& args,
                    const http::Request& request,
                    const http::ResponseHandler& responseHandler,
                    const http::ErrorHandler& errorHandler)
{
   boost::shared_ptr<http::IAsyncClient> pClient;
   std::string addr = getServerStringOption(kSpawnerAddress);

   FilePath socketPath(addr);
   if (socketPath.exists())
   {
      // the address is a file - connect via unix domain socket
      pClient.reset(new http::LocalStreamAsyncClient(ioService, socketPath));
   }
   else
   {
      std::string port = getServerStringOption(kSpawnerPort);
      pClient.reset(new http::TcpIpAsyncClient(ioService, addr, port));
   }

   // add the public key to the launcher executable environment
   // this will be forwarded to rsession when it is launched, which will allow it
   // to verify incoming connections/messages to ensure they are from rserver and are on
   // behalf of the user that actually owns the session
   profile.config.environment.push_back(std::make_pair(kRStudioSigningKey, s_publicKey));

   // write the profile to a string, which will be written to the launcher process via stdin
   std::string profileStr = json::write(r_util::sessionLaunchProfileToJson(profile));

   rstudio::spawner::impls::Job job;
   job.name = profile.context.scope.id();
   job.user = profile.context.username;
   job.exe = getServerStringOption(kLauncherPath);
   job.args = args;
   job.stdin = profileStr;
   job.cluster = getServerStringOption(kSpawnerDefaultCluster);

   http::Request& req = pClient->request();
   req.setMethod("POST");
   req.setUri("/v1/jobs");
   req.setBody(json::write(job.toJson()));
   req.setHeader("Cookie", createSpawnerAuthCookie(profile.context.username, request));
   pClient->execute(responseHandler, errorHandler);

   return Success();
}

Error initialize()
{
   using namespace core::system;

   // validate that the rsa public/private keys exist
   FilePath privateKey("/etc/rstudio/rsa.pem");
   if (!privateKey.exists())
      return keyFileNotFoundError(privateKey);

   FilePath publicKey("/etc/rstudio/rsa.pub");
   if (!publicKey.exists())
      return keyFileNotFoundError(publicKey);

   // ensure the private key is only user-readable
   FileMode fileMode = UserReadWriteGroupEveryoneReadMode;
   Error error = getFileMode(privateKey, &fileMode);
   if (error && (error.code() != boost::system::errc::not_supported))
      return error;

   if (fileMode != UserReadWriteMode)
   {
      return systemError(
         boost::system::errc::permission_denied,
         "The config file " + privateKey.absolutePath() + " must have "
         "user read/write permissions (to protect it's contents). "
         "Please change it's permissions to user read/write as "
         "follows: sudo chmod 0600 " + privateKey.absolutePath(),
         ERROR_LOCATION);
   }

   error = key_file::readSecureKeyFile(publicKey.absolutePath(), &s_publicKey);
   if (error)
      return error;

   std::string privateKeyStr;
   error = key_file::readSecureKeyFile(privateKey.absolutePath(), &privateKeyStr);
   if (error)
      return error;

   // protect the private key by putting it into a secure dictionary
   s_secureDict.reset(new secure_dictionary::SecureDictionary());
   s_secureDict->allocate();
   s_secureDict->set(kPrivateKey, privateKeyStr);

   return Success();
}

} // namespace spawner
} // namespace server
} // namespace rstudio
