/*
 * WorkspacesOptions.hpp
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

#ifndef SESSION_WORKSPACES_OPTIONS_HPP
#define SESSION_WORKSPACES_OPTIONS_HPP

#include <string>

#include <boost/utility.hpp>
#include <boost/date_time/posix_time/posix_time_duration.hpp>

#include <shared_core/FilePath.hpp>
#include <shared_core/SafeConvert.hpp>

namespace rstudio {
namespace core {
   class ProgramStatus;
}
}

namespace rstudio {
namespace session {
namespace workspaces {

// singleton
class Options;
Options& options();
   
class Options : boost::noncopyable
{
private:
   Options() {}
   friend Options& options();
   // COPYING: boost::noncopyable
   
public:
   core::ProgramStatus read(int argc, char * const argv[]);

   const std::string& programIdentity() const
   {
      return programIdentity_;
   }

   unsigned int minimumUserId() const { return 100; }

   const std::string& monitorSharedSecret() const
   {
      return monitorSharedSecret_;
   }

   const std::string& rpcSharedSecret() const
   {
      return rpcSharedSecret_;
   }

   int limitRpcClientUid() const
   {
      return limitRpcClientUid_;
   }

   std::int64_t timeout() const;

   core::FilePath userHomePath()
   {
      return userHomePath_;
   }

   core::FilePath userScratchPath()
   {
      return userScratchPath_;
   }

   core::FilePath pwbUserDataDir()
   {
      return pwbUserDataDir_;
   }

   core::FilePath vscodeUserDataDir() const
   {
      return vscodeUserDataDir_;
   }

   core::FilePath positronUserDataDir() const
   {
      return positronUserDataDir_;
   }

   std::string vscodeProfileDir() const
   {
      return vscodeProfileDir_;
   }

   std::string positronProfileDir() const
   {
      return positronProfileDir_;
   }

   bool clearVSCodeDbOnLogout() const
   {
      return clearVSCodeDbOnLogout_ == "1";
   }

   double vscodeSessionTimeoutKillHours() const
   {
      return vscodeSessionTimeoutKillHours_;
   }

   bool clearPositronDbOnLogout() const
   {
      return clearPositronDbOnLogout_ == "1";
   }

   double positronSessionTimeoutKillHours() const
   {
      return positronSessionTimeoutKillHours_;
   }

   core::FilePath sharedStoragePath()
   {
      return core::FilePath(sharedStoragePath_.c_str());
   }

   int sessionLimit()
   {
      return sessionLimit_;
   }

   bool showUserHomePage() const
   {
      return showUserHomePage_;
   }

   bool useLegacyHomepage() const
   {
      return useLegacyHomepage_;
   }

   core::FilePath wwwPath() const
   {
      return core::FilePath(wwwPath_.c_str());
   }

   bool allowProjectSharing() const
   {
      return allowProjectSharing_ == "1";
   }

   const std::string& wwwFrameOrigin() const
   {
      return wwwFrameOrigin_;
   }

   const std::string& firstProjectTemplatePath() const
   {
      return firstProjectTemplatePath_;
   }

   bool launcherSessionsEnabled() const
   {
      return launcherSessionsEnabled_ == "1";
   }

   bool launcherJobsEnabled() const
   {
      return launcherJobsEnabled_ == "1";
   }

   bool jupyterLabsEnabled() const
   {
      return jupyterLabsEnabled_ == "1";
   }

   bool jupyterNotebooksEnabled() const
   {
      return jupyterNotebooksEnabled_ == "1";
   }

   bool rstudioProEnabled() const
   {
      return rstudioProEnabled_ == "1";
   }

   bool vscodeEnabled() const
   {
      return vscodeEnabled_ == "1";
   }

   bool positronEnabled() const
   {
      return positronEnabled_ == "1";
   }

   bool sessionUseFileStorage() const
   {
      return sessionUseFileStorage_ == "1";
   }

   // Supplied by rserver. Should be passed directly through to the user_limit_status field in the model
   int userLimitStatus() const
   {
      // This is just for displaying a banner warning when the user limit is over, so if something
      // goes wrong, we just return -1 (under the limit).
      return core::safe_convert::stringTo<int>(userLimitStatus_, -1);
   }

private:
   std::string programIdentity_;
   std::string monitorSharedSecret_;
   std::string rpcSharedSecret_;
   int limitRpcClientUid_;
   core::FilePath userHomePath_;
   core::FilePath userScratchPath_;
   core::FilePath pwbUserDataDir_;
   core::FilePath vscodeUserDataDir_;
   core::FilePath positronUserDataDir_;
   std::string vscodeProfileDir_;
   std::string positronProfileDir_;
   std::string clearVSCodeDbOnLogout_;
   std::string clearPositronDbOnLogout_;
   std::string sharedStoragePath_;
   int sessionLimit_;
   std::string wwwPath_;
   std::string wwwFrameOrigin_;
   std::string allowProjectSharing_;
   bool showUserHomePage_;
   bool useLegacyHomepage_;
   std::string firstProjectTemplatePath_;

   std::string launcherSessionsEnabled_;
   std::string launcherJobsEnabled_;

   std::string jupyterLabsEnabled_;
   std::string jupyterNotebooksEnabled_;

   std::string rstudioProEnabled_;

   std::string vscodeEnabled_;
   double vscodeSessionTimeoutKillHours_;

   std::string positronEnabled_;
   double positronSessionTimeoutKillHours_;

   std::string sessionUseFileStorage_;

   std::string userLimitStatus_;
};

} // namespace workspaces
} // namespace session
} // namespace rstudio

#endif // SESSION_WORKSPACES_OPTIONS_HPP

