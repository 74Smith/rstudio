/*
 * VSCodeOptions.hpp
 *
 * Copyright (C) 2022 by RStudio, Inc.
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

#ifndef SERVER_VSCODE_OPTIONS_HPP
#define SERVER_VSCODE_OPTIONS_HPP

#include <boost/utility.hpp>

#include <core/ProgramOptions.hpp>

#include <shared_core/FilePath.hpp>

namespace rstudio {
namespace server {
namespace vscode {

// singleton
class Options;
Options& options();

class Options : boost::noncopyable
{
private:
   Options()
   {
   }
   friend Options& options();

   // COPYING: boost::noncopyable

public:
   // read options
   core::ProgramStatus read();
   virtual ~Options() {}

   bool enabled() const { return enabled_; }

   const std::string& exe() const { return exe_; }
   const std::string& version() const { return version_; }
   const std::string& minExtVersion() const { return minExtVersion_; }
   const std::string& args() const { return args_; }
   const std::string& userDataDir() const { return userDataDir_; }
   const std::string& vscodeSessionPath() const { return vscodeSessionPath_; }
   const std::vector<core::FilePath>& profileDirs() const { return profileDirs_; }

   const std::string& defaultSessionCluster() const { return defaultSessionCluster_; }
   const std::string& sessionClusters() const { return sessionClusters_; }
   const std::string& defaultSessionContainerImage() const { return defaultSessionContainerImage_; }
   const std::string& sessionContainerImages() const { return sessionContainerImages_; }

   bool sessionNoProfile() const { return sessionNoProfile_; }

   bool allowFileDownloads() const { return allowFileDownloads_; }
   bool allowFileUploads() const { return allowFileUploads_; }

   bool clearBrowserState() const { return clearBrowserState_; }

   double sessionTimeoutKillHours() const { return sessionTimeoutKillHours_; }

   void setUserDataDir(const std::string& userDataDir) { userDataDir_ = userDataDir; }

private:
   bool enabled_;

   std::string exe_;
   std::string version_;
   std::string minExtVersion_;
   std::string args_;
   std::string userDataDir_;

   std::string defaultSessionCluster_;
   std::string sessionClusters_;
   std::string defaultSessionContainerImage_;
   std::string sessionContainerImages_;

   std::string vscodeSessionPath_;
   std::vector<core::FilePath> profileDirs_;
   bool sessionNoProfile_;

   bool allowFileDownloads_;
   bool allowFileUploads_;

   bool clearBrowserState_;

   double sessionTimeoutKillHours_;
};

} // namespace vscode
} // namespace server
} // namespace rstudio

#endif // SERVER_VSCODE_OPTIONS_HPP

