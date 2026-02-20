/*
 * PositronOptions.hpp
 *
 * Copyright (C) 2023 by Posit Software, PBC.
 *
 * Unless you have received this program directly from Posit Software, PBC pursuant
 * to the terms of a commercial license agreement with Posit Software, PBC, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

#ifndef SERVER_POSITRON_OPTIONS_HPP
#define SERVER_POSITRON_OPTIONS_HPP

#include <boost/utility.hpp>

#include <core/ProgramOptions.hpp>
#include <core/ProgramStatus.hpp>

#include <shared_core/FilePath.hpp>

namespace rstudio {
namespace server {
namespace positron {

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
   const std::string& positronSessionPath() const { return positronSessionPath_; }
   const std::vector<core::FilePath>& profileDirs() const { return profileDirs_; }

   void setUserDataDir(const std::string& userDataDir) { userDataDir_ = userDataDir; }

   const std::string& defaultSessionCluster() const { return defaultSessionCluster_; }
   const std::string& sessionClusters() const { return sessionClusters_; }
   const std::string& defaultSessionContainerImage() const { return defaultSessionContainerImage_; }
   const std::string& sessionContainerImages() const { return sessionContainerImages_; }

   bool allowFileDownloads() const { return allowFileDownloads_; }
   bool allowFileUploads() const { return allowFileUploads_; }
   bool clearBrowserState() const { return clearBrowserState_; }

   bool sessionNoProfile() const { return sessionNoProfile_; }

   double sessionTimeoutKillHours() const { return sessionTimeoutKillHours_; }

private:
   bool initialized_ = false;
   core::ProgramStatus readStatus_ = core::ProgramStatus::run();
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

   std::string positronSessionPath_;
   std::vector<core::FilePath> profileDirs_;

   bool sessionNoProfile_;
   bool allowFileDownloads_;
   bool allowFileUploads_;

   bool clearBrowserState_;

   double sessionTimeoutKillHours_;
};

} // namespace positron
} // namespace server
} // namespace rstudio

#endif // SERVER_POSITRON_OPTIONS_HPP

