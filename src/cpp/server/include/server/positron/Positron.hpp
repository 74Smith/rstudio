/*
 * Positron.hpp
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

#ifndef SERVER_POSITRON_HPP
#define SERVER_POSITRON_HPP

#include <core/Version.hpp>

#include <core/system/Types.hpp>
#include <core/system/PosixGroup.hpp>

#include <shared_core/FilePath.hpp>

#include <server/positron/PositronOptions.hpp>

namespace rstudio {
namespace core {

class Error;

} // namespace core
} // namespace rstudio

namespace rstudio {
namespace server {
namespace positron {

struct PositronVersionInfo
{
   std::string version;
   std::string defaultVersion;
   std::string positronExe;
};

class PositronVersion
{
public:
   PositronVersion(int major, int minor, int patch, int buildNo) :
      isValid_(true),
      versionYear_(major),
      versionMonth_(minor),
      versionPatch_(patch),
      versionBuildNo_(buildNo)
   {
   }

   PositronVersion();

   // test constructor
   PositronVersion(const PositronVersionInfo& info);

   bool operator<(const PositronVersion& other) const;
   bool operator<=(const PositronVersion& other) const;
   bool operator>(const PositronVersion& other) const;
   bool operator>=(const PositronVersion& other) const;
   bool operator==(const PositronVersion& other) const;

   std::string toStr() const;

   static const std::string DEFAULT_VERSION;

   bool isValid() const { return isValid_; }
   int versionYear() const { return versionYear_; }
   int versionMonth() const { return versionMonth_; }
   int versionPatch() const { return versionPatch_; }
   int versionBuildNo() const { return versionBuildNo_; }

private:
   void initialize(const PositronVersionInfo& info);
   void parseVersion(const std::string& versionStr,
                     const std::string& defaultVersion = std::string());

   bool isValid_;
   int versionYear_;
   int versionMonth_;
   int versionPatch_;
   int versionBuildNo_;
};

core::system::Options positronOptions();
std::vector<std::string> sessionClusters();
std::set<std::string> sessionContainerImages();

core::FilePath globalExtensionsDir();
core::Error testExtensionDirWriteability(const core::system::User& user, bool& writeable);

bool isPositron(const std::string& type);

std::string scanForLatestPositronExe(const std::string& installDirPath);
std::string getExe();
bool validInstallation();

PositronVersion positronVersion();
core::Error getLicenseKey(const std::string& connectionToken, std::string* pLicenseKey);

core::Error setSessionFolder(const std::string& sessionId, const std::string& folderUri);
core::Error getSessionFolder(const std::string& sessionId, std::string* pFolderUri);
core::Error clearSessionState(const std::string& sessionId);
core::Error sendHeartbeatIfEnabled(const std::string& sessionId, const std::string& username);

core::Error initialize();

} // namespace positron
} // namespace server
} // namespace rstudio

#endif // SERVER_POSITRON_HPP

