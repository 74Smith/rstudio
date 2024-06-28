/*
 * VSCode.cpp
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

#include <server/vscode/VSCode.hpp>

#include <core/RegexUtils.hpp>
#include <core/http/HeaderCookieConstants.hpp>
#include <core/system/Crypto.hpp>
#include <core/system/PosixChildProcess.hpp>
#include <core/system/ShellUtils.hpp>
#include <core/system/Xdg.hpp>

#include <server/ServerUriHandlers.hpp>
#include <server/ServerOptions.hpp>
#include <server/auth/ServerAuthHandler.hpp>
#include <server/auth/ServerSecureUriHandler.hpp>
#include <server/session/ServerSessionProxy.hpp>
#include <server/session/ServerSessionRpc.hpp>
#include <server/vscode/VSCodeRpc.hpp>
#include <server/vscode/VSCodeDb.hpp>

#include <server_core/ServerDatabase.hpp>
#include <server_core/http/SecureCookie.hpp>

#include <shared_core/SafeConvert.hpp>

#include <session/SessionConstants.hpp>

#include "../ServerJobLauncher.hpp"

#include <boost/algorithm/string.hpp>

#include <shared_core/Error.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace vscode {

const std::string CodeServerVersion::DEFAULT_VERSION = "2024.04.7 PWB with Code: 1.87.0";

namespace errc {

enum errc_t
{
   Success = 0,
   IncompatibleVersions = 1
};

const std::string& vscodeCategory()
{
   static const std::string vscodeCategory = "vscode_error";
   return vscodeCategory;
}

} // errc namespace

namespace {

CodeServerVersion s_minCodeServerVersion = CodeServerVersion(3, 9, 3);
core::system::Options s_options;
std::vector<std::string> s_sessionClusters;
std::set<std::string> s_sessionContainerImages;

std::map<std::string, std::string> sessionFolderCache_;

core::system::Options parseOptionsFromString(const std::string& optionsStr)
{
   core::system::Options options;

   // split options by spaces
   std::vector<std::string> args;
   boost::split(args, optionsStr, boost::is_any_of(" "));

   for (const std::string& arg : args)
   {
      options.emplace_back(arg, std::string());
   }

   return options;
}

bool isHostOption(const core::system::Option& option)
{
   return boost::algorithm::icontains(option.first, "--host=");
}

void parseOptions()
{
   s_options = parseOptionsFromString(vscode::options().args());

   // If the host argument has been removed from vscode.conf, reintroduce it with the default value
   // of 0.0.0.0 to avoid unreachable sessions.
   system::Options::iterator iter = std::find_if(s_options.begin(), s_options.end(), isHostOption);
   if (iter == s_options.end())
      s_options.push_back(system::Option("--host=0.0.0.0", std::string()));
}

void parseSessionClusters()
{
   std::string clustersStr = vscode::options().sessionClusters();
   if (!clustersStr.empty())
      boost::algorithm::split(s_sessionClusters, clustersStr, boost::is_any_of(","));
}

void parseSessionsContainerImages()
{
   std::string imagesStr = vscode::options().sessionContainerImages();
   if (!imagesStr.empty())
      boost::algorithm::split(s_sessionContainerImages, imagesStr, boost::is_any_of(","));
}

void handleInvalidAuth(boost::shared_ptr<http::AsyncConnection> ptrConnection)
{
   // set the URL back to the original incoming URL before it was transformed for routing
   // this will ensure that if the user needs to sign in due to invalid auth, they are routed
   // to the correct place
   std::string originalUri = ptrConnection->request().headerValue(kSessionOriginalUri);
   const_cast<http::Request&>(ptrConnection->request()).setUri(originalUri);

   // make sure the redirect is not transformed
   ptrConnection->response().setHeader(kRStudioNoTransformRedirect, "1");

   // redirect to sign in
   auth::handler::refreshCredentialsThenContinue(ptrConnection);
}

} // anonymous namespace

core::system::Options vscodeOptions()
{
   return s_options;
}

FilePath globalExtensionsDir()
{
   auto it = std::find_if(s_options.begin(), s_options.end(),
                       [](const std::pair<std::string, std::string>& value)
                       {
                          return boost::contains(value.first, "--extensions-dir=");
                       });
   if (it == s_options.end())
      return FilePath();
   else
   {
      size_t pos = it->first.find('=') + 1;
      return FilePath(it->first.substr(pos));
   }
}

FilePath localExtensionsDir(const core::system::User& user)
{
   return core::system::xdg::userDataDir(user.getUsername(), user.getHomePath()).
      completePath("vscode-extensions");
}

Error testExtensionsDirWriteability(const core::system::User& user, bool& writeable)
{
   writeable = false;
   FilePath extensionsDir =
       globalExtensionsDir().isEmpty() ? localExtensionsDir(user) : globalExtensionsDir();

   if (extensionsDir.isEmpty())
   {
      LOG_DEBUG_MESSAGE("Could not determine VSCode extension directory");
      return Success();
   }

   core::system::ProcessOptions options;
   options.runAsUser = user.getUsername();

   std::string command = "test -w " + extensionsDir.getAbsolutePath() + "; echo $?";
   core::system::ProcessResult result;
   core::system::SyncChildProcess child(command, options);
   Error error = child.run(std::string(), &result);

   if (error)
   {
      error.addProperty("command", command);
      error.addProperty("description",
                        "Could not determine if VSCode global extensions directory is writeable.");
      return error;
   }
   else if (result.exitStatus != 0)
   {
      error = Error(errc::vscodeCategory(),
               result.exitStatus,
               "Could not determine if VSCode global extensions directory is writeable.",
               ERROR_LOCATION);
      error.addProperty("command", command);
      error.addProperty("stdout", command);
      error.addProperty("stderr", command);
      return error;
   }
   else if (!result.stdErr.empty())
   {
      LOG_WARNING_MESSAGE("Test VSCode extensions directory access for " + user.getUsername() +
                          " with command '" + command + "' returned error output: " + result.stdErr);
   }

   if (result.stdOut.at(0) == '0')
      writeable = true;
   return Success();
}

CodeServerVersion minCodeServerVersion()
{
   return s_minCodeServerVersion;
}

std::vector<std::string> sessionClusters()
{
   return s_sessionClusters;
}

std::set<std::string> sessionContainerImages()
{
   return s_sessionContainerImages;
}

bool CodeServerVersion::operator==(const CodeServerVersion& other) const
{
   return versionMajor() == other.versionMajor() &&
          versionMinor() == other.versionMinor() &&
          versionPatch() == other.versionPatch();
}

bool CodeServerVersion::operator<(const CodeServerVersion& other) const
{
   if (versionMajor() == other.versionMajor())
   {
      if (versionMinor() == other.versionMinor())
         return versionPatch() < other.versionPatch();
      else
         return versionMinor() < other.versionMinor();
   }
   else
      return versionMajor() < other.versionMajor();
}

bool CodeServerVersion::operator<=(const CodeServerVersion& other) const
{
   return !(*this > other);
}

bool CodeServerVersion::operator>(const CodeServerVersion& other) const
{
   return other < *this;
}

bool CodeServerVersion::operator>=(const CodeServerVersion& other) const
{
   return !(*this < other);
}

std::string CodeServerVersion::toStr() const
{
   return safe_convert::numberToString(versionMajor()) + "." +
          safe_convert::numberToString(versionMinor()) + "." +
          safe_convert::numberToString(versionPatch());
}

void CodeServerVersion::parseVersion(const std::string& versionStr,
                                     const std::string& defaultVersion)
{
   boost::smatch match;
   boost::regex versionRegex("^([\\d]+)\\.([\\d]+)(?:\\.|-b)([\\d]+)");
   if (regex_utils::search(versionStr.begin(), versionStr.end(), match, versionRegex))
   {
      versionMajor_ = safe_convert::stringTo(match[1], 0);
      versionMinor_ = safe_convert::stringTo(match[2], 0);
      versionPatch_ = safe_convert::stringTo(match[3], 0);
      if (versionStr.find(" PWB ") != std::string::npos)
         pwbCodeServer_ = true;
   }
   else
   {
      if (defaultVersion.empty())
      {
         isValid_ = false;
         LOG_ERROR_MESSAGE("Fatal error parsing VSCode code-server version: " + versionStr);
         return;
      }

      LOG_ERROR_MESSAGE("Invalid VSCode code-server version specified: " + versionStr +
                        " - assuming version " + defaultVersion);
      parseVersion(defaultVersion);
   }
}

void CodeServerVersion::initialize(const CodeServerVersionInfo& info)
{
   // Could not find code server
   if (info.codeServerExe == "")
      return;
   isValid_ = true;
   versionMajor_ = versionMinor_ = versionPatch_ = 0;

   if (info.version == "auto")
   {
      // attempt to run code-server version command to determine the version
      std::string versionCommand = info.codeServerExe + " --version";
      core::system::ProcessOptions options;
      options.threadSafe = true;
      core::system::SyncChildProcess child(versionCommand, options);

      core::system::ProcessResult result;
      Error error = child.run(std::string(), &result);
      if (error)
      {
         error.addProperty("description",
                           "Could not automatically determine VSCode code-server version. "
                              "Assuming version " + info.defaultVersion);
         LOG_ERROR(error);
         parseVersion(info.defaultVersion);
         return;
      }

      if (result.exitStatus != 0)
      {
         LOG_ERROR_MESSAGE("Could not automatically determine VSCode code-server version. Command " + versionCommand +
                           " failed with exit code " + safe_convert::numberToString(result.exitStatus) +
                           "\nStdout: " + result.stdOut + "\nStderr: " + result.stdErr);

         LOG_ERROR_MESSAGE("Assuming VSCode code-server version " + info.defaultVersion);
         parseVersion(info.defaultVersion);
         return;
      }

      if (!result.stdErr.empty())
      {
         LOG_WARNING_MESSAGE("VSCode code-server version command " + versionCommand +
                             " returned error output: "  + result.stdErr);
      }

      parseVersion(result.stdOut, info.defaultVersion);
      return;
   }

   parseVersion(info.version);
}

std::string CodeServerVersion::authKeyCookieName() const
{
   if (isPWBCodeServer())
      return "vscode-tkn"; // Use vscode's --connection-token - the ?tkn option 
   else
      return *this > vscode::CodeServerVersion(4, 0, 0) ? "code-server-session" : "key";
}

std::string CodeServerVersion::disableUpdateSwitch() const
{
   // Due to versioning, the flag to disable automatic update depends on
   // the version of code-server.
   // Note that versions 3.3.0 - 3.7.3 had no update disable flag at all!
    if (*this >= vscode::CodeServerVersion(3, 7, 4))
      return "--disable-update-check";
   else if (*this < vscode::CodeServerVersion(3, 3, 0))
      return "--disable-updates";
   else
      return std::string();
}

bool CodeServerVersion::disableSSL() const
{
   // Disable SSL with code-server 3.9.3 sessions due to a code-server bug in
   // that version
   return !isPWBCodeServer() && (*this <= vscode::CodeServerVersion(3, 9, 3));
}

CodeServerVersion::CodeServerVersion(const CodeServerVersionInfo& info)
{
   initialize(info);
}

core::Error setSessionFolder(const std::string& sessionId, const std::string& folderUri)
{
   auto it = sessionFolderCache_.find(sessionId);
   if (it != sessionFolderCache_.end())
   {
      if (it->second == folderUri)
         return Success();
      else
         it->second = folderUri;
   }
   else
   {
      sessionFolderCache_[sessionId] = folderUri;
   }
    
   boost::shared_ptr<database::IConnection> dbConnection;
   Error error = getConnection(&dbConnection, "VS Code session folder update");
   if (error)
      return error;
   return insertOrUpdateSessionFolder(sessionId, folderUri, dbConnection);
}

Error getSessionFolder(const std::string& sessionId, std::string* pFolderUri)
{
   auto it = sessionFolderCache_.find(sessionId);
   if (it != sessionFolderCache_.end())
   {
      *pFolderUri = it->second;
      return Success();
   }

   boost::shared_ptr<database::IConnection> dbConnection;
   Error error = getConnection(&dbConnection, "VS Code session folder retrieval");
   if (error)
      return error;
   error = selectSessionFolder(sessionId, pFolderUri, dbConnection);
   if (!error)
   {
      sessionFolderCache_[sessionId] = *pFolderUri;
      return Success();
   }
   return error;
}

Error clearSessionState(const std::string sessionId)
{
   sessionFolderCache_.erase(sessionId);
   boost::shared_ptr<database::IConnection> dbConnection;
   Error error = getConnection(&dbConnection, "VS Code session state clear");
   if (error)
      return error;
   return vscode::deleteSessionState(sessionId, dbConnection);
}

std::string getExe()
{

   // prefer env val
   std::string envVal = core::system::getenv(kVSCodePathEnvVar);
   if (!envVal.empty() && FilePath(envVal).exists())
   {
      return envVal;
   }

   // use exe 
   if (FilePath(options().exe()).exists()) {
      return options().exe();
   }

   // use default path
   if (FilePath(kVSCodePathDefault).exists()) 
   {
      return kVSCodePathDefault;
   }
   else if (FilePath(kVSCodePathDefaultAlt).exists())
   {
      return kVSCodePathDefaultAlt;
   }
   else
      LOG_WARNING_MESSAGE("The pwb-code-server install not found at expected path: " kVSCodePathDefault);

   // use PATH
   FilePath vscodeOnPath;
   Error error = core::system::findProgramOnPath(kVSCodeExecutableName, &vscodeOnPath);
   if (error)
   {
      vscodeOnPath = FilePath();
   }
   if (vscodeOnPath.exists())
   {
      return vscodeOnPath.getAbsolutePath();
   }
   return "";
}

bool validInstallation()
{
   return getExe() != "";
}

CodeServerVersion::CodeServerVersion()
{
   CodeServerVersionInfo info;
   info.codeServerExe = getExe();
   info.version = options().version();
   info.defaultVersion = DEFAULT_VERSION;

   initialize(info);
}


CodeServerVersion codeServerVersion()
{
   static CodeServerVersion version;
   return version;
}

Error sessionPassword(const std::string& sessionId,
                      std::string* pPassword)
{
   // we generate the password by combining the session identifier with some static magic and then encrypting
   // the value using the secure-cookie-key - this makes the password strong and secure (assuming security of the key)
   // while making it simple to calculate and obviating the need to store it on disk
   std::string sessionPassword = sessionId + ":2e41d0f11a264e3996242270eefc3cf4";
   std::vector<unsigned char> data;
   std::copy(sessionPassword.begin(), sessionPassword.end(), std::back_inserter(data));

   std::string keyStr = core::http::secure_cookie::getKey();
   std::vector<unsigned char> key;
   std::copy(keyStr.begin(), keyStr.end(), std::back_inserter(key));

   std::vector<unsigned char> encrypted;
   Error error = core::system::crypto::aesEncrypt(data, key, encrypted);
   if (error)
   {
      error.addProperty("description",
                        "Could not calculate VS Code session password for session " + sessionId);
      return error;
   }

   std::string encryptedPassword;
   error = core::system::crypto::base64Encode(encrypted, encryptedPassword);
   if (error)
   {
      error.addProperty("description",
                        "Could not calculate VS Code session password for session " + sessionId);
      return error;
   }

   if (codeServerVersion().isPWBCodeServer())
   {
      // Tokens in connection-token options in vscode are limited to 0-9, a-z, A-Z, and - 
      std::replace( encryptedPassword.begin(), encryptedPassword.end(), '/', 's');
      std::replace( encryptedPassword.begin(), encryptedPassword.end(), '=', 'e');
      std::replace( encryptedPassword.begin(), encryptedPassword.end(), '+', 'x');
      std::replace( encryptedPassword.begin(), encryptedPassword.end(), '-', 'd');
   }

   *pPassword = encryptedPassword;
   return Success();
}

Error initialize()
{
   ProgramStatus status = vscode::options().read();
   if (status.exit())
      return systemError(boost::system::errc::protocol_error, ERROR_LOCATION);

   parseOptions();
   parseSessionClusters();
   parseSessionsContainerImages();

   if (options().enabled())
   {
      const bool isValidInstall = validInstallation();
      if (!isValidInstall)
      {
         LOG_WARNING_MESSAGE("VS Code sessions are enabled but the VS Code Server installation is not valid. To install VS Code "
            "Server please follow the instructions here: https://docs.posit.co/ide/server-pro/vscode_sessions/installation.html. "
            "To disable VS Code sessions, set enabled=0 in vscode.conf.");
      }

      CodeServerVersion version = codeServerVersion();
      if (isValidInstall && !version.isValid())
      {
         return Error(boost::system::errc::invalid_argument,
                      "Invalid VSCode code-server version specified. Please specify a 3-part version number (e.g., 4.14.1)",
                      ERROR_LOCATION);
      }
      
      if (isValidInstall && !version.isPWBCodeServer() && (version < minCodeServerVersion()))
      {
         LOG_WARNING_MESSAGE("VSCode code-server version " + version.toStr() +
            " is less than the required version " + minCodeServerVersion().toStr() +
            " sessions will start without the Posit Workbench VS Code extension. To switch"
            " to current code-server run 'rstudio-server configure-vs-code'"
            " to regenerate the vscode.conf configuration file.");
      }

      LOG_INFO_MESSAGE("Detected VSCode " + version.codeServerName() + " version " + version.toStr());

      if (isValidInstall && !version.isPWBCodeServer() && (vscode::codeServerVersion() <= vscode::CodeServerVersion(3, 9, 3)))
         LOG_WARNING_MESSAGE("Upgrade code-server to enable session SSL for VSCode sessions");

      // Set default option value based on isPWBCodeServer
      if (options().userDataDir().empty())
         options().setUserDataDir(version.isPWBCodeServer() ? "~/.vscode-server" : "~/.local/share/code-server");
      // if the user data dir starts with "$HOME", replace it with ~
      // typically we don't perform this replacement, but this is an exception because
      // the arument is passed to code server which performs the explansion
      else if (options().userDataDir().find("$HOME") == 0)
         options().setUserDataDir("~" + options().userDataDir().substr(5));

      http::AsyncUriHandlerFunction authFunc = &handleInvalidAuth;
      uri_handlers::addProxyHandler("/vscode", auth::secureAsyncHttpHandler(session_proxy::proxyVSCodeRequest,
                                                                            authFunc,
                                                                            true,
                                                                            true));
   
      session_rpc::addHttpProxyHandler(kWriteSessionState, boost::bind(&handleWriteStateRpc, _1, _2));
   }

   return Success();
}

} // namespace vscode
} // namespace server
} // namespace rstudio
