/*
 * VSCode.cpp
 *
 * Copyright (C) 2021 by RStudio, Inc.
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
#include <core/system/Crypto.hpp>
#include <core/system/PosixChildProcess.hpp>
#include <core/system/ShellUtils.hpp>
#include <core/system/Xdg.hpp>

#include <server/auth/ServerAuthHandler.hpp>
#include <server/auth/ServerSecureUriHandler.hpp>
#include <server/ServerSessionProxy.hpp>
#include <server/ServerUriHandlers.hpp>

#include <server_core/http/HeaderConstants.hpp>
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

const std::string CodeServerVersion::DEFAULT_VERSION = "3.8.1";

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

std::string s_minExtVersion;
core::system::Options s_options;
std::vector<std::string> s_sessionClusters;
std::set<std::string> s_sessionContainerImages;

const char* kDefaultRSWExtensionVersion = "0.0.43";
const char* kRSWExtensionName = "rstudio-workbench";

std::string extensionDownloadName()
{
   std::string name(kRSWExtensionName);
   name.append("-");
   name.append(s_minExtVersion);
   name.append(".vsix");
   return name;
}

std::string extensionDirectoryName()
{
   std::string name("rstudio.");
   name.append(kRSWExtensionName);
   name.append("-");
   name.append(s_minExtVersion);
   return name;
}

void parseVersion(const std::string& versionStr, int* pMajor, int* pMinor, int* pPatch)
{
   boost::smatch match;
   boost::regex versionRegex("^([\\d]+).([\\d]+).([\\d]+)");
   if (regex_utils::search(versionStr.begin(), versionStr.end(), match, versionRegex))
   {
      *pMajor = safe_convert::stringTo(match[1], 0);
      *pMinor = safe_convert::stringTo(match[2], 0);
      *pPatch = safe_convert::stringTo(match[3], 0);
   }
   else
   {
      *pMajor = *pMinor = *pPatch = -1;
   }
}

void parseMinExtensionVersion()
{
   s_minExtVersion = kDefaultRSWExtensionVersion;
   int major, minor, patch;
   std::string configMinExtVersion = options().minExtVersion();
   parseVersion(configMinExtVersion, &major, &minor, &patch);
   if (major < 0)
   {
      LOG_ERROR_MESSAGE("Invalid minimum VSCode extension version specified: " +
                        configMinExtVersion +
                        " - assuming version " +
                        std::string(kDefaultRSWExtensionVersion));
   }
   else
   {
      int defaultMajor, defaultMinor, defaultPatch;
      parseVersion(kDefaultRSWExtensionVersion, &defaultMajor, &defaultMinor, &defaultPatch);
      if (major > defaultMajor ||
          (major == defaultMajor &&
           (minor > defaultMinor ||
            (minor == defaultMinor &&
             patch > defaultPatch))))
      {
         s_minExtVersion = configMinExtVersion;
      }
   }
}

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

FilePath userDataDir(const core::system::User& user)
{
   auto it = std::find_if(s_options.begin(), s_options.end(),
                          [](const std::pair<std::string, std::string>& value) {
                            return value.first == "--user-data-dir";
                          });
   if (it != s_options.end())
      return FilePath::resolveAliasedPath(it->second, user.getHomePath());

   std::string rstudioDataDir =
      core::system::xdg::userDataDir(user.getUsername(), user.getHomePath()).getAbsolutePath();
   return FilePath(boost::replace_all_copy(rstudioDataDir, "rstudio", "code-server"));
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

bool globalExtensionInstalled()
{
   FilePath dir = globalExtensionsDir();
   return dir.exists() && dir.completePath(extensionDirectoryName()).exists();
}

FilePath localExtensionsDir(const core::system::User& user)
{
   return userDataDir(user).completePath("extensions");
}

bool localExtensionInstalled(const core::system::User& user)
{
   FilePath dir = localExtensionsDir(user);
   return dir.exists() && dir.completePath(extensionDirectoryName()).exists();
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
      return(
         Error(errc::vscodeCategory(),
               result.exitStatus,
               "Could not determine if VSCode global extensions directory is writeable. Command '" +
                    command + "' failed with exit code " +
                    safe_convert::numberToString(result.exitStatus) +
                    "\nStdout: " + result.stdOut +
                    "\nStderr: " + result.stdErr,
               ERROR_LOCATION));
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

Error downloadExtension(const core::system::User& user)
{
   FilePath dir = userDataDir(user);
   std::string downloadName = extensionDownloadName();
   if (dir.completeChildPath(downloadName).exists())
   {
      return Success();
   }

   std::string command = "curl -L https://rsw-vscode-extension.s3.amazonaws.com/" + downloadName +
                         " -o " + shell_utils::escape(dir.getAbsolutePath()) + "/" + downloadName;

   core::system::ProcessOptions options;
   options.runAsUser = user.getUsername();

   core::system::ProcessResult result;
   core::system::SyncChildProcess child(command, options);
   Error error = child.run(std::string(), &result);
   if (error)
   {
      error.addProperty("command", command);
      error.addProperty("description", "Could not install the VS Code RStudio Workbench extension");
      return error;
   }
   if (result.exitStatus != 0)
   {
      return(Error(errc::vscodeCategory(),
                   result.exitStatus,
                   "Could not install VS Code RStudio Workbench extension. Command '" + command +
                       "' failed with exit code " +
                       safe_convert::numberToString(result.exitStatus) +
                       "\nStdout: " + result.stdOut + "\nStderr: " + result.stdErr,
                   ERROR_LOCATION));
   }
   if (!result.stdErr.empty())
   {
      LOG_WARNING_MESSAGE("Download VS Code RStudio Workbench extension '" + command +
                          "' returned error output: " + result.stdErr);
   }
   return Success();
}

Error installLocalExtension(const core::system::User& user)
{
   Error error = downloadExtension(user);
   if (error)
      return error;

   std::string requiredVersion;
   std::string foundVersion;
   if (!codeServerVersion().isExtensionCompatible(&requiredVersion, &foundVersion))
   {
      std::string message =
         "Could not install VS Code extension for RStudio Workbench; requires code-server '" +
         requiredVersion + "' and found code-server '" + foundVersion + "'.";
      return (Error(errc::vscodeCategory(),
                    errc::IncompatibleVersions,
                    message,
                    ERROR_LOCATION));
   }

   FilePath extensionPath = userDataDir(user).completeChildPath(extensionDownloadName());
   std::string command =
       vscode::options().exe() + " --install-extension " + extensionPath.getAbsolutePath();

   core::system::ProcessOptions options;
   options.runAsUser = user.getUsername();

   core::system::SyncChildProcess child(command, options);
   core::system::ProcessResult result;
   error = child.run(std::string(), &result);
   if (error)
   {
      error.addProperty("command", command);
      error.addProperty("description", "Could not install the VS Code extension for RStudio Workbench.");
      return error;
   }
   if (result.exitStatus != 0)
   {
      return (Error(errc::vscodeCategory(),
                    result.exitStatus,
                    "Could not install the VS Code extension for RStudio Workbench. Command '" +
                       command + "' failed with exit code " +
                       safe_convert::numberToString(result.exitStatus) +
                       "\nStdout: " + result.stdOut +
                       "\nStderr: " + result.stdErr,
                    ERROR_LOCATION));
   }
   if (!result.stdErr.empty())
   {
      LOG_WARNING_MESSAGE("Install VS Code RStudio Workbench extension '" + command +
                          "' returned error output: " + result.stdErr);
   }
   return Success();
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

bool CodeServerVersion::isExtensionCompatible(std::string* pRequiredVersion,
                                              std::string* pFoundVersion) const
{
   *pRequiredVersion = "3.8.1";
   *pFoundVersion = toStr();
   if (versionMajor() < 3 || versionMinor() < 8)
      return false;
   return true;
}

void CodeServerVersion::parseVersion(const std::string& versionStr,
                                     const std::string& defaultVersion)
{
   vscode::parseVersion(versionStr, &versionMajor_, &versionMinor_, &versionPatch_);
   if (versionMajor_ < 0)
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

CodeServerVersion::CodeServerVersion(const CodeServerVersionInfo& info)
{
   initialize(info);
}

CodeServerVersion::CodeServerVersion()
{
   CodeServerVersionInfo info;
   info.codeServerExe = options().exe();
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

   *pPassword = encryptedPassword;
   return Success();
}

Error initialize()
{
   ProgramStatus status = vscode::options().read();
   if (status.exit())
      return systemError(boost::system::errc::protocol_error, ERROR_LOCATION);

   parseMinExtensionVersion();
   parseOptions();
   parseSessionClusters();
   parseSessionsContainerImages();

   if (vscode::options().enabled())
   {
      CodeServerVersion version = codeServerVersion();
      if (!version.isValid())
      {
         return Error(boost::system::errc::invalid_argument,
                      "Invalid VSCode code-server version specified. Please specify a 3-part version number (e.g., 3.8.1)",
                      ERROR_LOCATION);
      }
      LOG_INFO_MESSAGE("Detected VSCode code-server version " + version.toStr());

      if (!vscode::globalExtensionsDir().isEmpty() && !vscode::globalExtensionInstalled())
         LOG_WARNING_MESSAGE("VS Code's RStudio Workbench extension has not been installed.");

      http::AsyncUriHandlerFunction authFunc = &handleInvalidAuth;
      uri_handlers::addProxyHandler("/vscode", auth::secureAsyncHttpHandler(session_proxy::proxyVSCodeRequest,
                                                                            authFunc,
                                                                            true,
                                                                            true));
   }

   return Success();
}

} // namespace vscode
} // namespace server
} // namespace rstudio
