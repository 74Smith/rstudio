/*
 * LauncherOptions.hpp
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

#ifndef LAUNCHER_OPTIONS_HPP
#define LAUNCHER_OPTIONS_HPP

#include <string>

#include <boost/utility.hpp>

#include <server_core/SecureDictionary.hpp>
#include <core/FilePath.hpp>

#include <server/launcher/LauncherConstants.hpp>
#include <monitor/MonitorConstants.hpp>

namespace rstudio {
namespace core {
   class ProgramStatus;
}
}

namespace rstudio {
namespace launcher {

// singleton
class Options ;
Options& options();   
   
class Options : boost::noncopyable
{
private:
   Options() {}
   friend Options& options();
   // COPYING: boost::noncopyable
   
public:
   core::ProgramStatus read(int argc, char * const argv[]);

   std::string serverUser() const
   {
      return std::string(serverUser_.c_str());
   }

   std::string pamProfile() const
   {
      return std::string(pamProfile_.c_str());
   }

   bool pamSessionsClose() const
   {
      return pamSessionsClose_;
   }

   bool pamSessionsEnabled() const
   {
      return pamSessionsEnabled_;
   }

   std::string monitorSharedSecret() const
   {
      return secrets_.get(kMonitorSharedSecretEnvVar);
   }

   std::string sharedSecret() const
   {
      return secrets_.get(kLauncherSharedSecretEnvVar);
   }

   core::FilePath rVersionsPath() const
   {
      return rVersionsPath_;
   }

   std::string sharedStoragePath() const
   {
      return sharedStoragePath_;
   }

   bool projectSharingEnabled() const
   {
      return projectSharingEnabled_;
   }

   bool stdinMode() const
   {
      return stdinMode_;
   }

   std::string rserverAddress() const
   {
      return rserverAddress_;
   }

   std::string rserverPort() const
   {
      return rserverPort_;
   }

   std::string rsessionPort() const
   {
      return rsessionPort_;
   }

   bool logStderr() const
   {
      return logStderr_;
   }

   bool createContainerUser() const
   {
      return createContainerUser_;
   }

   std::string containerUserUid() const
   {
      return containerUserUid_;
   }

   std::string containerUserGid() const
   {
      return containerUserGid_;
   }

private:
   std::string serverUser_;
   std::string pamProfile_;
   bool pamSessionsClose_;
   bool pamSessionsEnabled_;
   core::secure_dictionary::SecureDictionary secrets_;
   core::FilePath rVersionsPath_;
   std::string sharedStoragePath_;
   bool projectSharingEnabled_;
   bool stdinMode_;
   std::string rserverAddress_;
   std::string rserverPort_;
   std::string rsessionPort_;
   bool logStderr_;
   bool createContainerUser_;
   std::string containerUserUid_;
   std::string containerUserGid_;
};

} // namespace launcher
} // namespace rstudio

#endif // LAUNCHER_OPTIONS_HPP

