/*
 * LauncherOptions.hpp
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

#ifndef LAUNCHER_OPTIONS_HPP
#define LAUNCHER_OPTIONS_HPP

#include <string>

#include <boost/utility.hpp>

#include <server_core/SecureDictionary.hpp>
#include <server_core/launcher/LauncherConstants.hpp>
#include <shared_core/FilePath.hpp>

#include <monitor/MonitorConstants.hpp>

namespace rstudio {
namespace core {
   class ProgramStatus;
}
}

namespace rstudio {
namespace launcher {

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

   bool pamSessionsRequirePasswordPrompt() const
   {
      return pamSessionsRequirePasswordPrompt_;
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

   std::string containerUserGroups() const
   {
      return containerUserGroups_;
   }

   std::string containerUserHomeDir() const
   {
      return containerUserHomeDir_;
   }

   std::string containerUserShell() const
   {
      return containerUserShell_;
   }

   bool forwardEnvironment() const
   {
      return forwardEnvironment_;
   }

   std::string serverAddress() const
   {
      return serverAddress_;
   }

   std::string serverPort() const
   {
      return serverPort_;
   }

   bool verifySslCerts() const
   {
      return verifySslCerts_;
   }

   int connectionTimeout() const
   {
      return connectionTimeout_;
   }

   bool sessionUseFileStorage() const
   {
      return sessionUseFileStorage_;
   }

   std::string editorExecPath() const
   {
      return editorExecPath_;
   }

   // set method mostly for testing
   void setEditorExecPath(const std::string& val)
   {
      editorExecPath_ = val;
   }

   std::string awsRoleArn() const
   {
      return awsRoleArn_;
   }

   std::string awsRoleSessionName() const
   {
      return awsRoleSessionName_;
   }

   core::FilePath runtimeDir() const
   {
      return core::FilePath(runtimeDir_);
   }

   std::string databricksInstance() const
   {
      return databricksInstance_;
   }

   std::string snowflakeAccount() const
   {
      return snowflakeAccount_;
   }

   std::string snowflakeRole() const
   {
      return snowflakeRole_;
   }

private:
   std::string serverUser_;
   std::string pamProfile_;
   bool pamSessionsClose_;
   bool pamSessionsEnabled_;
   bool pamSessionsRequirePasswordPrompt_;
   core::secure_dictionary::SecureDictionary secrets_;
   core::FilePath rVersionsPath_;
   std::string sharedStoragePath_;
   bool projectSharingEnabled_;
   bool stdinMode_;
   bool logStderr_;
   bool createContainerUser_;
   std::string containerUserUid_;
   std::string containerUserGid_;
   std::string containerUserGroups_;
   std::string containerUserHomeDir_;
   std::string containerUserShell_;
   bool forwardEnvironment_;
   std::string serverAddress_;
   std::string serverPort_;
   bool verifySslCerts_;
   int connectionTimeout_;
   bool sessionUseFileStorage_;
   std::string editorExecPath_;
   std::string awsRoleArn_;
   std::string awsRoleSessionName_;
   std::string runtimeDir_;
   std::string databricksInstance_;
   std::string snowflakeAccount_;
   std::string snowflakeRole_;
};

} // namespace launcher
} // namespace rstudio

#endif // LAUNCHER_OPTIONS_HPP

