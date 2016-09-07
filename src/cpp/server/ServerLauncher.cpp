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

#include <core/http/LocalStreamAsyncClient.hpp>

#include <monitor/MonitorConstants.hpp>

#include <server/ServerLicense.hpp>
#include <server/ServerProcessMonitor.hpp>
#include <server/ServerOptionsOverlay.hpp>
#include <server/ServerPasswordManager.hpp>
#include <server/ServerErrorCategory.hpp>
#include <server/ServerOptionsOverlay.hpp>

#include <server/launcher/LauncherConstants.hpp>

#include <server/ServerSessionManager.hpp>

#include "ServerPAMAuth.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace launcher {

namespace {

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

Error enqueueSessionLaunch(
      boost::shared_ptr<secure_dictionary::SecureDictionary> ptrSecrets,
      UidType serverUserUid,
      boost::asio::io_service& ioService,
      const r_util::SessionLaunchProfile& profile)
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

   // emit launch request
   boost::shared_ptr<http::LocalStreamAsyncClient> pClient(
    new http::LocalStreamAsyncClient(ioService, 
         FilePath(std::string(kLauncherSocketPath)),
         false, // log to stderr
         serverUserUid));
   http::Request& req = pClient->request();
   req.setMethod("POST"); 
   req.setUri(kLaunchEndpoint);
   req.setBody(ostr.str());
   req.addHeader(http::Header(kLauncherSharedSecretHeader, 
            ptrSecrets->get(kLauncherSharedSecretEnvVar)));
   pClient->execute(handleLaunchResponse, handleLaunchError);

   return Success();
}

bool usePamSessions()
{
   return getServerBoolOption(kAuthPamSessionsEnabled) &&
          server::license::isProfessionalEdition();
}

} // anonymous namespace

Error initialize()
{
   // only use the supervisor when pam sessions are enabled
   bool pamSessionsEnabled = usePamSessions();
   if (pamSessionsEnabled)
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
            boost::bind(enqueueSessionLaunch, ptrSecrets, serverUser.userId, 
                        _1, _2));

      // pass server-user
      std::vector<std::string> args;
      args.push_back("--server-user");
      args.push_back(server::options().serverUser());
      args.push_back("--pam-profile");
      args.push_back(server::getServerStringOption(kAuthPamSessionsProfile));
      args.push_back("--pam-sessions-close");
      args.push_back(server::getServerStringOption(kAuthPamSessionsClose));
      args.push_back("--" kServerProjectSharing);
      args.push_back(server::getServerStringOption(kServerProjectSharing));
      args.push_back("--" kSharedStoragePath);
      args.push_back(server::options().getOverlayOption(kSharedStoragePath));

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
   }

   return Success();
}

} // namespace launcher
} // namespace server
} // namespace rstudio

