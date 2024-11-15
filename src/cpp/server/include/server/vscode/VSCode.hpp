/*
 * VSCode.hpp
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

#ifndef SERVER_VSCODE_HPP
#define SERVER_VSCODE_HPP

#include <core/Version.hpp>

#include <core/system/Types.hpp>
#include <core/system/PosixGroup.hpp>

#include <shared_core/FilePath.hpp>

#include <server/vscode/VSCodeOptions.hpp>

namespace rstudio {
namespace core {

class Error;

} // namespace core
} // namespace rstudio

namespace rstudio {
namespace server {
namespace vscode {

struct CodeServerVersionInfo
{
   std::string version;
   std::string defaultVersion;
   std::string codeServerExe;
};

class CodeServerVersion
{
public:
   CodeServerVersion(int major, int minor, int patch) :
      isValid_(true),
      versionMajor_(major),
      versionMinor_(minor),
      versionPatch_(patch),
      pwbCodeServer_(false)
   {
   }

   CodeServerVersion();

   // test constructor
   CodeServerVersion(const CodeServerVersionInfo& info);

   bool operator<(const CodeServerVersion& other) const;
   bool operator<=(const CodeServerVersion& other) const;
   bool operator>(const CodeServerVersion& other) const;
   bool operator>=(const CodeServerVersion& other) const;
   bool operator==(const CodeServerVersion& other) const;

   std::string toStr() const;

   static const std::string DEFAULT_VERSION;

   bool isValid() const { return isValid_; }
   int versionMajor() const { return versionMajor_; }
   int versionMinor() const { return versionMinor_; }
   int versionPatch() const { return versionPatch_; }
   bool isPWBCodeServer() const { return pwbCodeServer_; }

   // helpers returning values that differ based on code-server version
   std::string authKeyCookieName() const;
   std::string disableUpdateSwitch() const;
   bool disableSSL() const;

   std::string codeServerName() const { return isPWBCodeServer() ? "PWB code server" : "code server"; }

private:
   void initialize(const CodeServerVersionInfo& info);
   void parseVersion(const std::string& versionStr,
                     const std::string& defaultVersion = std::string());

   bool isValid_;
   int versionMajor_;
   int versionMinor_;
   int versionPatch_;
   bool pwbCodeServer_ = false;
};

core::system::Options vscodeOptions();
std::vector<std::string> sessionClusters();
std::set<std::string> sessionContainerImages();

core::FilePath globalExtensionsDir();
core::Error testExtensionsDirWriteability(const core::system::User& user, bool& writeable);

core::Error sessionPassword(const std::string& sessionId,
                            const std::string& username,
                            std::string* pPassword);

bool isVsCode(const std::string& type);

bool validInstallation();

CodeServerVersion codeServerVersion();

std::string vscodeCookieName();

core::Error setSessionFolder(const std::string& sessionId, const std::string& folderUri);
core::Error getSessionFolder(const std::string& sessionId, std::string* pFolderUri);
core::Error clearSessionState(const std::string sessionId);

core::Error initialize();

} // namespace vscode
} // namespace server
} // namespace rstudio

#endif // SERVER_VSCODE_HPP

