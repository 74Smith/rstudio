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
#include <server_core/SecureDictionary.hpp>

#include <core/r_util/RVersionsPosix.hpp>
#include <core/r_util/RSessionLaunchProfile.hpp>


#include <core/http/Cookie.hpp>
#include <core/http/LocalStreamAsyncClient.hpp>
#include <server_core/http/SecureCookie.hpp>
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

#include <session/SessionOptionsOverlay.hpp>

#include "ServerPAMAuth.hpp"
#include "ServerSpawner.hpp"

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

bool spawnerSsl()
{
   return getServerBoolOption(kSpawnerUseSsl) &&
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

Error addCredentials(r_util::SessionLaunchProfile* pProfile)
{
   if (passwordManager().isActive())
   {
      if (useSpawner() && !spawnerSsl())
      {
         // if we are launching sessions through the spawner, we can only safely forward
         // the user's password over an SSL connection, otherwise it could be sniffed
         // if SSL is not enabled, do not forward the password
         return Success();
      }

      // do we have a password?
      const char * pw = passwordManager().get(pProfile->context.username);
      if (pw == NULL)
         return Error(errc::AuthenticationError, ERROR_LOCATION);

      // it is still valid?
      if (!pam_auth::pamLogin(pProfile->context.username, pw))
         return Error(errc::AuthenticationError, ERROR_LOCATION);

      // okay, add it to the profile
      pProfile->password = std::string(pw);
   }

   return Success();
}

core::Error writeSessionLaunchProfile(const r_util::SessionLaunchProfile& profile,
                                      std::string* pStr)
{
   // make a copy of the profile so we can modify it
   r_util::SessionLaunchProfile launchProfile = profile;

   // add credentials if necessary
   Error error = addCredentials(&launchProfile);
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
      args.push_back("--pam-sessions-enabled");
      args.push_back("1");

      args.push_back("--pam-profile");
      args.push_back(server::getServerStringOption(kAuthPamSessionsProfile));
      args.push_back("--pam-sessions-close");
      args.push_back(server::getServerStringOption(kAuthPamSessionsClose));
   }
   else
   {
      args.push_back("--pam-sessions-enabled");
      args.push_back("0");
   }

   return args;
}

std::vector<std::string> getSpawnerLauncherArgs(const core::system::user::User& user)
{
   std::vector<std::string> args = getLauncherArgs();

   // spawner mode uses rserver-launcher in "stdin" mode
   // this causes the executable to receive its command from stdin instead of reading from a socket
   // this is done so that rserver-launcher can set up the session executable
   // on the host picked by the spawner
   args.push_back("--" kLauncherStdinMode);

   // callback address for sessions to communicate back to rserver over tcp
   args.push_back("--" kRServerAddress);
   args.push_back(server::options().getOverlayOption(kSpawnerSessionsCallbackAddress));
   args.push_back("--" kRServerTcpPort);
   args.push_back(server::options().wwwPort());

   if (!getServerStringOption(kSpawnerSessionsContainerImage).empty())
   {
      // if we are using containers, the rsession process needs to bind to
      // a port explicitly instead of choosing a port
      args.push_back("--" kWwwPortSessionOption);
      args.push_back(kContainerSessionDefaultPort);

      // also enable stderr logging since containers have an ephemeral syslog
      args.push_back("--log-stderr");

      if (getServerBoolOption(kSpawnerSessionsCreateContainerUser))
      {
         // create user within the container
         std::string uid = safe_convert::numberToString(user.userId);
         std::string gid = safe_convert::numberToString(user.groupId);

         args.push_back("--" kLauncherCreateContainerUser);
         args.push_back("1");

         args.push_back("--" kLauncherContainerUserUid);
         args.push_back(uid);

         args.push_back("--" kLauncherContainerGroupGid);
         args.push_back(gid);
      }
   }

   return args;
}

Error spawnerSessionLaunch(boost::asio::io_service& ioService,
                           const r_util::SessionLaunchProfile& profile,
                           const http::Request& request,
                           const http::ResponseHandler& onLaunch,
                           const http::ErrorHandler& onError)
{
   // add credentials (if possible) to the launch profile
   r_util::SessionLaunchProfile launchProfile = profile;

   Error error = addCredentials(&launchProfile);
   if (error)
      return error;

   core::system::user::User user;
   error = core::system::user::userFromUsername(profile.context.username, &user);
   if (error)
      return error;

   return spawner::launchSession(launchProfile, getSpawnerLauncherArgs(user),
                                 request, onLaunch ? onLaunch : handleLaunchResponse,
                                 onError ? onError : handleLaunchError);
}

Error enqueueSessionLaunch(
      boost::shared_ptr<secure_dictionary::SecureDictionary> ptrSecrets,
      UidType serverUserUid,
      boost::asio::io_service& ioService,
      const r_util::SessionLaunchProfile& profile,
      const http::Request& request,
      const http::ResponseHandler& onLaunch,
      const http::ErrorHandler& onError)
{
   // short circuit - if we are in Spawner mode and this is a request to launch an actual session
   // use the spawnerSessionLaunch function to route this request through the Job Spawner
   if (useSpawner() && profile.executablePath.find("rsession") != std::string::npos)
      return spawnerSessionLaunch(ioService, profile, request, onLaunch, onError);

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
   pClient->execute(onLaunch ? onLaunch : handleLaunchResponse, onError ? onError : handleLaunchError);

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
            boost::bind(enqueueSessionLaunch, ptrSecrets, serverUser.userId, _1, _2, _3, _4, _5));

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

   if (!usePamSessions())
   {
      // if we are not using PAM sessions, we need to copy over the PATH variable
      // this is important for sessions, where things like the terminal depend on some sort
      // of path to find bash
      //
      // normally this would be picked up when logging into PAM, but since PAM won't be used
      // we will take the PATH of this currently running process as a fallback
      // this is the same mechanism that used to be used in ServerSessionManager::launchAndTrackSession
      environment.push_back(std::make_pair("PATH", core::system::getenv("PATH")));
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

