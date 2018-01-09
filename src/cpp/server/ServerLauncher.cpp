/*
 * ServerLauncher.cpp
 *
 * Copyright (C) 2009-16 by RStudio, Inc.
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

#include "ServerLauncher.hpp"

#include <queue>

#include <core/Thread.hpp>
#include <core/SecureDictionary.hpp>

#include <core/r_util/RVersionsPosix.hpp>
#include <core/r_util/RSessionLaunchProfile.hpp>


#include <core/http/Cookie.hpp>
#include <core/http/LocalStreamAsyncClient.hpp>
#include <core/http/SecureCookie.hpp>
#include <core/http/TcpIpAsyncClient.hpp>

#include <core/system/Crypto.hpp>

#include <monitor/MonitorConstants.hpp>

#include <server/ServerLicense.hpp>
#include <server/ServerProcessMonitor.hpp>
#include <server/ServerOptionsOverlay.hpp>
#include <server/ServerPasswordManager.hpp>
#include <server/ServerErrorCategory.hpp>
#include <server/ServerOptionsOverlay.hpp>

#include <server/launcher/LauncherConstants.hpp>

#include <server/ServerSessionManager.hpp>

#include <impls/Job.hpp>

#include "ServerPAMAuth.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace launcher {

namespace {

bool usePamSessions()
{
   return getServerBoolOption(kAuthPamSessionsEnabled) &&
          server::license::isProfessionalEdition();
}

bool useSpawner()
{
   return getServerBoolOption(kSpawnerSessionsEnabled) &&
         server::license::isProfessionalEdition();
}

void handleLaunchResponse(const http::Response& response)
{
   // no action necessary here (this just lets us know that the session
   // launched successfully)
}

void handleLaunchError(const Error& error)
{
   if (!http::isConnectionTerminatedError(error))
      LOG_ERROR(error);
}

Error addCredentials(r_util::SessionLaunchProfile* pProfile,
                     bool encryptPassword)
{
   if (passwordManager().isActive())
   {
      // do we have a password?
      const char * pw = passwordManager().get(pProfile->context.username);
      if (pw == NULL)
         return Error(errc::AuthenticationError, ERROR_LOCATION);

      // it is still valid?
      if (!pam_auth::pamLogin(pProfile->context.username, pw))
         return Error(errc::AuthenticationError, ERROR_LOCATION);

      // okay, add it to the profile
      if (!encryptPassword)
         pProfile->password = std::string(pw);
      else
      {
         // encrypt password using secure-cookie-key and random iv
         std::string iv;
         std::string encryptedPassword;
         core::system::crypto::encryptDataAsBase64EncodedString(std::string(pw),
                                                                http::secure_cookie::getKey(),
                                                                &iv,
                                                                &encryptedPassword);
         pProfile->password = encryptedPassword;
         pProfile->config.environment.push_back(std::make_pair(kLauncherEncryptedPasswordIv, iv));
      }
   }

   return Success();
}

core::Error writeSessionLaunchProfile(const r_util::SessionLaunchProfile& profile,
                                      std::string* pStr,
                                      bool encryptPassword = false)
{
   // make a copy of the profile so we can modify it
   r_util::SessionLaunchProfile launchProfile = profile;

   // add credentials if necessary
   Error error = addCredentials(&launchProfile, encryptPassword);
   if (error)
      return error;

   // write the profile as json
   using namespace r_util;
   json::Object profileJson = sessionLaunchProfileToJson(launchProfile);
   std::ostringstream ostr;
   json::write(profileJson, ostr);

   *pStr = ostr.str();
   return Success();
}

std::vector<std::string> getLauncherArgs()
{
   std::vector<std::string> args;
   args.push_back("--server-user");
   args.push_back(server::options().serverUser());
   args.push_back("--" kServerProjectSharing);
   args.push_back(server::getServerStringOption(kServerProjectSharing));
   args.push_back("--" kSharedStoragePath);
   args.push_back(server::options().getOverlayOption(kSharedStoragePath));

   if (usePamSessions())
   {
      args.push_back("--pam-profile");
      args.push_back(server::getServerStringOption(kAuthPamSessionsProfile));
      args.push_back("--pam-sessions-close");
      args.push_back(server::getServerStringOption(kAuthPamSessionsClose));
   }

   return args;
}

std::vector<std::string> getSpawnerLauncherArgs()
{
   std::vector<std::string> args = getLauncherArgs();

   if (!usePamSessions())
   {
      // disable PAM sessions when launching rserver-launcher if the setting is disabled
      args.push_back("--pam-sessions-enabled");
      args.push_back("0");
   }

   // spawner mode uses rserver-launcher in "stdin" mode
   // this causes the executable to receive its command from stdin instead of reading from a socket
   // this is done so that rserver-launcher can set up the session executable
   // on the host picked by the spawner
   args.push_back("--" kLauncherStdinMode);

   return args;
}

std::string createSpawnerAuthCookie(const std::string& username, const http::Request& request)
{
   http::Cookie authCookie =
         http::secure_cookie::createSecureCookie("user-id", username, request,
                                                 boost::posix_time::time_duration(1, 0, 0, 0),
                                                 "/", false);

   return authCookie.cookieHeaderValue();
}

Error spawnerSessionLaunch(boost::asio::io_service& ioService,
                           const r_util::SessionLaunchProfile& profile,
                           const http::Request& request)
{
   std::string profileStr;
   Error error = writeSessionLaunchProfile(profile, &profileStr, true);
   if (error)
      return error;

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

   spawner::impls::Job job;
   job.name = profile.context.scope.id();
   job.user = profile.context.username;
   job.exe = getServerStringOption(kLauncherPath);
   job.args = getSpawnerLauncherArgs();
   job.stdin = profileStr;
   job.cluster = getServerStringOption(kSpawnerDefaultCluster);

   http::Request& req = pClient->request();
   req.setMethod("POST");
   req.setUri("/v1/jobs");
   req.setBody(json::write(job.toJson()));
   req.setHeader("Cookie", createSpawnerAuthCookie(profile.context.username, request));
   pClient->execute(handleLaunchResponse, handleLaunchError);

   return Success();
}

Error enqueueSessionLaunch(
      boost::shared_ptr<secure_dictionary::SecureDictionary> ptrSecrets,
      UidType serverUserUid,
      boost::asio::io_service& ioService,
      const r_util::SessionLaunchProfile& profile,
      const http::Request& request)
{
   // short circuit - if we are in Spawner mode and this is a request to launch an actual session
   // use the spawnerSessionLaunch function to route this request through the Job Spawner
   if (useSpawner() && profile.executablePath.find("rsession") != std::string::npos)
      return spawnerSessionLaunch(ioService, profile, request);

   // otherwise, use the traditional launching mechanism
   std::string profileStr;
   Error error = writeSessionLaunchProfile(profile, &profileStr);
   if (error)
      return error;

   // emit launch request
   boost::shared_ptr<http::LocalStreamAsyncClient> pClient(
    new http::LocalStreamAsyncClient(ioService, 
         FilePath(std::string(kLauncherSocketPath)),
         false, // log to stderr
         serverUserUid));
   http::Request& req = pClient->request();
   req.setMethod("POST"); 
   req.setUri(kLaunchEndpoint);
   req.setBody(profileStr);
   req.addHeader(http::Header(kLauncherSharedSecretHeader, 
            ptrSecrets->get(kLauncherSharedSecretEnvVar)));
   pClient->execute(handleLaunchResponse, handleLaunchError);

   return Success();
}

} // anonymous namespace

Error initialize()
{
   // generate a unique secret for the launcher
   boost::shared_ptr<secure_dictionary::SecureDictionary> ptrSecrets =
      boost::make_shared<secure_dictionary::SecureDictionary>();
   ptrSecrets->allocate();
   ptrSecrets->set(kLauncherSharedSecretEnvVar,
                   core::system::generateUuid());

   // look up the user ID for the server user (we expect the socket to be
   // owned by this user)
   core::system::user::User serverUser;
   Error error = core::system::user::userFromUsername(
         options().serverUser(), &serverUser);
   if (error)
      return error;

   // install a custom handler for session launching
   sessionManager().setSessionLaunchFunction(
            boost::bind(enqueueSessionLaunch, ptrSecrets, serverUser.userId, _1, _2, _3));

   std::vector<std::string> args = getLauncherArgs();

   // environment
   core::system::Options environment;
   environment.push_back(std::make_pair(
                              kMonitorSharedSecretEnvVar,
                              server::options().monitorSharedSecret()));
   environment.push_back(std::make_pair(
                              kLauncherSharedSecretEnvVar,
                              ptrSecrets->get(kLauncherSharedSecretEnvVar)));
   if (getServerBoolOption(kServerRVersionsMultiple))
   {
      environment.push_back(std::make_pair(
                              kRStudioRVersionsPath,
                              server::getServerPathOption(kRVersionsPath)
                                                          .absolutePath()));
   }

   // register the launcher executable with the process monitor
   processMonitor().registerProcess(
     getServerPathOption(kLauncherPath),
     args,
     environment,
     true);

   return Success();
}

} // namespace launcher
} // namespace server
} // namespace rstudio

