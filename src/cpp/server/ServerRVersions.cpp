/*
 * ServerRVersions.cpp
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

#include "ServerRVersions.hpp"

#include <boost/foreach.hpp>
#include <boost/algorithm/string.hpp>
#include <boost/algorithm/string/predicate.hpp>

#include <shared_core/Error.hpp>
#include <core/FileSerializer.hpp>
#include <core/Thread.hpp>

#include <core/json/JsonRpc.hpp>

#include <core/r_util/RVersionsPosix.hpp>

#include <core/text/DcfParser.hpp>
#include <core/system/PosixUser.hpp>

#include <server_core/RVersionsScanner.hpp>

#include <session/SessionProcessConfigFilter.hpp>

#include <server/ServerConstants.hpp>
#include <server/ServerOptionsOverlay.hpp>
#include <server/DBActiveSessionsStorage.hpp>
#include <server/session/ServerSessionManager.hpp>

#include "ServerUserProfiles.hpp"
#include "ServerREnvironment.hpp"

#include "server-config.h"

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace r_versions {
  
namespace {

boost::mutex s_versionsMutex;
boost::shared_ptr<RVersionsScanner> s_scanner;

void filterSessionLaunchProfile(core::r_util::SessionLaunchProfile* pProfile)
{
   if (getServerBoolOption(kServerRVersionsMultiple))
   {
      // ensure that the user is allowed to have multiple R versions
      using namespace user_profiles;
      UserProfile profile = profileForUser(pProfile->context.username);
      if (profile.rVersionsMultiple == boost::none ||
          profile.rVersionsMultiple.get() == true)
      {
         core::system::setenv(
           &(pProfile->config.environment),
           kRStudioRVersionsPath,
           server::getServerPathOption(kRVersionsPath).getAbsolutePath());
      }
   }
}

Error scanRVersions()
{
   LOCK_MUTEX(s_versionsMutex)
   {
      bool rSessions = options().getOverlayOption(kRStudioProSessionsEnabled) == "1";
      // create an R version scanner to scan for versions available on this system
      s_scanner.reset(
               new RVersionsScanner(getServerBoolOption(kServerRVersionsScan),
                                    options().rsessionWhichR(),
                                    options().rldpathPath(),
                                    options().rsessionLdLibraryPath(),
                                    user_profiles::defaultRVersion(),
                                    user_profiles::rHomeDirs(),
                                    getServerStringOption(kServerModulesBinPath)));

      // scan for available R versions
      std::vector<r_util::RVersion> versions = s_scanner->getRVersions();

      // cache system/fallback R version in ServerREnvironment
      // which is used by a few places to get the default
      // that code is available in open source as well whereas this is not,
      // so we cannot simply remove it entirely and redirect calls here
      // if this code does not execute, ServerREnvironment will check for the default
      // version itself, but if we run, we override it here as we have more pro-specific
      // R version information
      std::string errorMessage;
      r_util::RVersion sysVersion;
      bool success = s_scanner->detectSystemRVersion(&sysVersion, &errorMessage);
      if (!success)
      {
         if (rSessions)
            LOG_ERROR_MESSAGE(errorMessage);
      }
      else
      {
         r_environment::setRVersion(sysVersion);
      }

      // set a process config filter
      server::setProcessConfigFilter(session::processConfigFilter(
         [](const system::User& user, const core::FilePath& userScratchPath)
         {
            if (options().sessionUseFileStorage())
               return std::shared_ptr<core::r_util::IActiveSessionsStorage>(new r_util::FileActiveSessionsStorage(userScratchPath,
                         rstudio::session::filePathToProjectId(userScratchPath, FilePath(server::options().getOverlayOption(kSharedStoragePath)))));
            else
               return std::shared_ptr<core::r_util::IActiveSessionsStorage>(new storage::DBActiveSessionsStorage(user));
         },
         versions,
         getServerBoolOption(kServerProjectSharing),
         server::options().getOverlayOption(kSharedStoragePath)));

      // convert to json and write to file (for later reading by
      // the config filter for session launches and rsession for
      // presenting a list of available versions in the IDE)
      return r_util::writeRVersionsToFile(server::getServerPathOption(kRVersionsPath), versions);
   }
   END_LOCK_MUTEX

   // thread error - nothing we can do here, so return success
   // (error has already been logged)
   return Success();
}

} //anonymous namespace

bool reloadConfiguration()
{
   LOG_INFO_MESSAGE("Reloading R versions configuration...");

   Error error = scanRVersions();
   if (error)
   {
      LOG_ERROR_MESSAGE("Failed to reload R versions configuration");
      LOG_ERROR(error);
   }
   else
   {
      LOG_INFO_MESSAGE("Successfully reloaded R versions configuration");
   }

   return !static_cast<bool>(error);
}

Error initialize()
{
   // bail if multi-version is disabled
   if (!getServerBoolOption(kServerRVersionsMultiple))
   {
      // remove any existing r_versions file when it's disabled
      FilePath versionsPath = server::getServerPathOption(kRVersionsPath);
      Error error = versionsPath.removeIfExists();
      if (error)
         LOG_ERROR(error);

      LOG_DEBUG_MESSAGE("Multiple versions of R disabled with r-versions-multiple=0");
      return Success();
   }

   Error error = scanRVersions();
   if (error)
      LOG_ERROR(error);


   const FilePath& rVersionsPath = server::getServerPathOption(kRVersionsPath);
   if (core::system::effectiveUserIsRoot())
   {
      // ensure versions file is owned by the server user
      // this ensures that it can be written to even when we drop privilege
      system::User serverUser;
      error = system::User::getUserFromIdentifier(options().serverUser(), serverUser);
      if (error) 
      {
         error.addProperty("description",
                           "Could not retrieve system information for user " + options().serverUser() +
                           ". Is 'server-user' in rserver.conf configured correctly and does the configured user exist?");
         LOG_ERROR(error);
      }

      // To avoid sending misleading error messages with root_squash filesystems
      // where the file already has the correct permissions, check if a chown is
      // necessary before trying it.
      bool shouldChown = true;
      struct stat st;
      if (::lstat(rVersionsPath.getAbsolutePath().c_str(), &st) == 0 &&
          st.st_uid == serverUser.getUserId() && st.st_gid == serverUser.getGroupId())
      {
         shouldChown = false;
      }

      if (shouldChown)
      {
         error = rVersionsPath.changeOwnership(serverUser);
         if (error)
         {
            error.addProperty("description",
                              "Could not change owner for path " + server::getServerPathOption(kRVersionsPath).getAbsolutePath() +
                              ". Is root squash enabled?");
            LOG_ERROR(error);
         }
      }
   }

   // install a session launch profile filter to pass along the kRVersionsPath
   sessionManager().addSessionLaunchProfileFilter(filterSessionLaunchProfile);

   if (getCachedVersions().empty() && options().getOverlayOption(kRStudioProSessionsEnabled) == "1")
   {
      LOG_WARNING_MESSAGE("RStudio Pro sessions are enabled but the R installation is not valid. "
         "To install R please follow the instructions here: https://docs.posit.co/resources/install-r/. "
         "To disable RStudio Pro sessions, set rstudio-pro-sessions-enabled=0 in rserver.conf.");
   }

   // success!
   return Success();
}

std::vector<core::r_util::RVersion> getCachedVersions()
{
   std::vector<core::r_util::RVersion> versions;

   LOCK_MUTEX(s_versionsMutex)
   {
      if (s_scanner)
         versions = s_scanner->getRVersions();
   }
   END_LOCK_MUTEX

   return versions;
}

} // namespace r_versions
} // namespace server
} // namespace rstudio

