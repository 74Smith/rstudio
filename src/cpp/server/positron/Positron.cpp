/*
 * Positron.cpp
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

#include <server/positron/Positron.hpp>

#include <core/RegexUtils.hpp>
#include <core/system/Environment.hpp>
#include <core/http/HeaderCookieConstants.hpp>
#include <core/system/Crypto.hpp>
#include <core/system/PosixChildProcess.hpp>
#include <core/system/ShellUtils.hpp>
#include <core/system/Xdg.hpp>

#include <server/ServerUriHandlers.hpp>
#include <server/auth/ServerAuthHandler.hpp>
#include <server/auth/ServerSecureUriHandler.hpp>
#include <server/code_server/CodeServer.hpp>
#include <server/positron/PositronDb.hpp>
#include <server/session/ServerSessionProxy.hpp>
#include <server/session/ServerSessionRpc.hpp>

#include <server_core/http/SecureCookie.hpp>

#include <shared_core/SafeConvert.hpp>

#include <session/SessionConstants.hpp>

#include "PositronKey.hpp"
#include "../ServerJobLauncher.hpp"

#include <boost/algorithm/string.hpp>

#include <shared_core/Error.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace positron {

const std::string PositronVersion::DEFAULT_VERSION = "2026.03.0 build 174"; // POSITRON_VERSION
namespace errc {

enum errc_t
{
   Success = 0,
   IncompatibleVersions = 1
};

const std::string& positronCategory()
{
   static const std::string positronCategory = "positron_error";
   return positronCategory;
}

} // errc namespace

namespace {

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
   s_options = parseOptionsFromString(positron::options().args());

   // If the host argument has been removed from positron.conf, reintroduce it with the default value
   // of 0.0.0.0 to avoid unreachable sessions.
   system::Options::iterator iter = std::find_if(s_options.begin(), s_options.end(), isHostOption);
   if (iter == s_options.end())
      s_options.push_back(system::Option("--host=0.0.0.0", std::string()));

   // Use a fixed path for custom bootstrap extensions so it survives positron
   // upgrades and is independent of the selected positron installation.
   std::string bootstrapDir = core::system::xdg::systemConfigDir()
      .completePath("positron-custom-bootstrap").getAbsolutePath();
   s_options.insert(s_options.begin(),
                    system::Option("--bootstrap-extensions-dir=" + bootstrapDir, std::string()));
}

void parseSessionClusters()
{
   std::string clustersStr = positron::options().sessionClusters();
   if (!clustersStr.empty())
      boost::algorithm::split(s_sessionClusters, clustersStr, boost::is_any_of(","));
}

void parseSessionsContainerImages()
{
   std::string imagesStr = positron::options().sessionContainerImages();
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

core::system::Options positronOptions()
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

Error testExtensionDirWriteability(const core::system::User& user, bool& writeable)
{
   if (globalExtensionsDir().isEmpty())
      return Success();

   writeable = false;
   core::system::ProcessOptions options;
   options.runAsUser = user.getUsername();

   std::string command = "test -w " + globalExtensionsDir().getAbsolutePath() + "; echo $?";
   core::system::ProcessResult result;
   core::system::SyncChildProcess child(command, options);
   Error error = child.run(std::string(), &result);

   if (error)
   {
      error.addProperty("command", command);
      error.addProperty("description",
                        "Could not determine if Positron global extensions directory is writeable.");
      return error;
   }

   if (result.stdOut.at(0) == '0')
      writeable = true;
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

bool PositronVersion::operator==(const PositronVersion& other) const
{
   return versionYear() == other.versionYear() &&
          versionMonth() == other.versionMonth() &&
          versionPatch() == other.versionPatch() &&
          versionBuildNo() == other.versionBuildNo();
}

bool PositronVersion::operator<(const PositronVersion& other) const
{
   if (versionYear() == other.versionYear())
   {
      if (versionMonth() == other.versionMonth())
      {
         if (versionPatch() == other.versionPatch())
            return versionBuildNo() < other.versionBuildNo();
         
         return versionPatch() < other.versionPatch();
      }
      
      return versionMonth() < other.versionMonth();
   }
   
   return versionYear() < other.versionYear();
}

bool PositronVersion::operator<=(const PositronVersion& other) const
{
   return !(*this > other);
}

bool PositronVersion::operator>(const PositronVersion& other) const
{
   return other < *this;
}

bool PositronVersion::operator>=(const PositronVersion& other) const
{
   return !(*this < other);
}

std::string PositronVersion::toStr() const
{

   return safe_convert::numberToString(versionYear()) +
          (versionMonth() < 10 ? ".0" : ".") + 
          safe_convert::numberToString(versionMonth()) + "." +
          safe_convert::numberToString(versionPatch()) + "-" +
          safe_convert::numberToString(versionBuildNo());
}

void PositronVersion::parseVersion(const std::string& versionStr,
                                     const std::string& defaultVersion)
{
   boost::smatch match;
   boost::regex versionRegex("([\\d]{4})\\.([\\d]{2})\\.([\\d]{1}) build ([\\d]+)");
   if (regex_utils::search(versionStr.begin(), versionStr.end(), match, versionRegex))
   {
      versionYear_ = safe_convert::stringTo(match[1], 0);
      versionMonth_ = safe_convert::stringTo(match[2], 0);
      versionPatch_ = safe_convert::stringTo(match[3], 0);
      versionBuildNo_ = safe_convert::stringTo(match[4], 0);
   }
   else
   {
      if (defaultVersion.empty())
      {
         isValid_ = false;
         LOG_ERROR_MESSAGE("Fatal error parsing Positron version: " + versionStr);
         return;
      }

      LOG_ERROR_MESSAGE("Invalid Positron version specified: " + versionStr +
                        " - assuming version " + defaultVersion);
      parseVersion(defaultVersion);
   }
}

void PositronVersion::initialize(const PositronVersionInfo& info)
{
   isValid_ = true;
   versionYear_ = versionMonth_ = versionPatch_ = versionBuildNo_ = 0;

   if (info.version == "auto")
   {
      // attempt to run version command to determine the version
      std::string versionCommand = info.positronExe + " --version";
      core::system::ProcessOptions options;
      options.threadSafe = true;
      core::system::SyncChildProcess child(versionCommand, options);

      core::system::ProcessResult result;
      Error error = child.run(std::string(), &result);
      if (error)
      {
         error.addProperty("description",
                           "Could not automatically determine Positron version. "
                              "Assuming version " + info.defaultVersion);
         LOG_ERROR(error);
         parseVersion(info.defaultVersion);
         return;
      }

      if (result.exitStatus != 0)
      {
         LOG_ERROR_MESSAGE("Could not automatically determine Positron version. Command " + versionCommand +
                           " failed with exit code " + safe_convert::numberToString(result.exitStatus) +
                           "\nStdout: " + result.stdOut + "\nStderr: " + result.stdErr);

         LOG_ERROR_MESSAGE("Assuming Positron version " + info.defaultVersion);
         parseVersion(info.defaultVersion);
         return;
      }

      if (!result.stdErr.empty())
      {
         LOG_WARNING_MESSAGE("Positron version command " + versionCommand +
                             " returned error output: "  + result.stdErr);
      }

      parseVersion(result.stdOut, info.defaultVersion);
      return;
   }

   parseVersion(info.version);
}

PositronVersion::PositronVersion(const PositronVersionInfo& info)
{
   initialize(info);
}

// Scans the given directory for subdirectories containing a positron-server binary,
// detects each version, and returns the exe path with the highest version.
std::string scanForLatestPositronExe(const std::string& installDirPath)
{
   FilePath installDir(installDirPath);
   if (!installDir.exists() || !installDir.isDirectory())
      return std::string();

   std::vector<FilePath> children;
   Error error = installDir.getChildren(children);
   if (error)
   {
      LOG_ERROR(error);
      return std::string();
   }

   std::string bestExe;
   PositronVersion bestVersion(0, 0, 0, 0);
   bool foundAny = false;
   bool foundVersion = false;
   int candidateCount = 0;

   for (const FilePath& child : children)
   {
      if (!child.isDirectory())
         continue;

      FilePath candidateExe = child.completePath("bin/positron-server");
      if (!candidateExe.exists())
         continue;

      ++candidateCount;
      std::string exePath = candidateExe.getAbsolutePath();

      // Run --version to detect the version
      std::string versionCommand = exePath + " --version";
      core::system::ProcessOptions procOptions;
      procOptions.threadSafe = true;
      core::system::SyncChildProcess proc(versionCommand, procOptions);

      core::system::ProcessResult result;
      Error versionError = proc.run(std::string(), &result);
      if (versionError || result.exitStatus != 0)
      {
         LOG_WARNING_MESSAGE("Could not determine version for Positron at " + exePath +
                             (versionError ? ": " + versionError.getMessage() : ""));
         // Still consider this as a candidate if it's the only one
         if (!foundAny)
         {
            bestExe = exePath;
            foundAny = true;
         }
         continue;
      }

      PositronVersionInfo info;
      info.positronExe = exePath;
      info.version = result.stdOut;
      info.defaultVersion = "";

      // Parse the version from the --version output
      PositronVersion candidateVersion(info);
      if (!candidateVersion.isValid())
      {
         LOG_WARNING_MESSAGE("Could not parse version for Positron at " + exePath);
         if (!foundAny)
         {
            bestExe = exePath;
            foundAny = true;
         }
         continue;
      }

      LOG_DEBUG_MESSAGE("Found Positron " + candidateVersion.toStr() + " at " + exePath);

      if (!foundVersion || candidateVersion > bestVersion)
      {
         bestExe = exePath;
         bestVersion = candidateVersion;
         foundAny = true;
         foundVersion = true;
      }
   }

   if (foundAny)
   {
      std::string versionStr = foundVersion ? bestVersion.toStr() : "unknown";
      LOG_INFO_MESSAGE("Selected Positron at " + bestExe +
                       " (version " + versionStr + ") from " +
                       safe_convert::numberToString(candidateCount) + " installation(s)");
   }

   return bestExe;
}

std::string scanForLatestPositronExe()
{
   return scanForLatestPositronExe(kPositronInstallDir);
}

std::string getExe()
{
   static const std::string s_exe = []() -> std::string
   {
      // 1. Prefer env var
      std::string envVal = core::system::getenv(kPositronPathEnvVar);
      if (!envVal.empty() && FilePath(envVal).exists())
         return envVal;

      // 2. Use exe from positron.conf
      if (FilePath(options().exe()).exists())
         return options().exe();

      // 3. Scan kPositronInstallDir for installed versions, select the most recent
      std::string scannedExe = scanForLatestPositronExe();
      if (!scannedExe.empty())
         return scannedExe;

      // 4. Fall back to default path
      if (FilePath(kPositronPathDefault).exists())
         return std::string(kPositronPathDefault);

      // 5. Fall back to PATH search
      FilePath positronOnPath;
      Error error = core::system::findProgramOnPath(kPositronExecutableName, &positronOnPath);
      if (!error && positronOnPath.exists())
         return positronOnPath.getAbsolutePath();

      return std::string();
   }();

   return s_exe;
}

bool validInstallation()
{
   return getExe() != "";
}

PositronVersion::PositronVersion()
{
   PositronVersionInfo info;
   info.positronExe = getExe();
   info.version = options().version();
   info.defaultVersion = DEFAULT_VERSION;

   initialize(info);
}


PositronVersion positronVersion()
{
   static PositronVersion version;
   return version;
}

Error getLicenseKey(const std::string& connectionToken, std::string* pLicenseKey)
{
   // start building license key with the provided connection token
   *pLicenseKey = "{\"connection_token\":\"" + connectionToken + "\","
                  "\"issuer\":\"" + kPositronLicenseIssuer + "\","
                  "\"licensee\":\"" + kPositronLicenseLicensee + "\",";

   // calculate and set the timestamp (miliseconds since epoch)
   boost::posix_time::ptime now = boost::posix_time::microsec_clock::universal_time();
   boost::posix_time::ptime epoch(boost::gregorian::date(1970, 1, 1));
   std::string timestamp = safe_convert::numberToString((now - epoch).total_milliseconds());

   pLicenseKey->append("\"timestamp\":\"" + timestamp + "\",");

   std::string payload(connectionToken + kPositronLicenseIssuer + kPositronLicenseLicensee + timestamp);
   std::string signature;
   Error error = system::crypto::rsaSign(payload, licenseKey(), &signature);
   if (error)
      return error;
   
   std::vector<unsigned char> signatureData;
   std::copy(signature.begin(), signature.end(), std::back_inserter(signatureData));
   std::string signatureHeader;
   error = system::crypto::base64Encode(signatureData, signatureHeader);
   if (error)
      return error;
   
   pLicenseKey->append("\"signature\": \"" + signatureHeader + "\"}");

   return Success();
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
   Error error = positron::getConnection(&dbConnection, "Positron session folder update");
   if (error)
      return error;
   return positron::insertOrUpdateSessionFolder(sessionId, folderUri, dbConnection);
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
   Error error = positron::getConnection(&dbConnection, "Positron session folder retrieval");
   if (error)
      return error;
   error = positron::selectSessionFolder(sessionId, pFolderUri, dbConnection);
   if (!error)
   {
      sessionFolderCache_[sessionId] = *pFolderUri;
      return Success();
   }
   return error;
}

Error clearSessionState(const std::string& sessionId)
{
   sessionFolderCache_.erase(sessionId);
   boost::shared_ptr<database::IConnection> dbConnection;
   Error error = positron::getConnection(&dbConnection, "Positron session state clear");
   if (error)
      return error;
   return positron::deleteSessionState(sessionId, dbConnection);
}

bool isPositron(const std::string& type) 
{
   return boost::iequals(type, "positron");
}

Error sendHeartbeatIfEnabled(const std::string& sessionId,
   const std::string& username)
{
   if (options().sessionTimeoutKillHours() > 0.0)
      return code_server::insertSessionHeartbeat(sessionId, username, code_server::Product::Positron);

   return Success();
}

Error initialize()
{
   ProgramStatus status = positron::options().read();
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
         LOG_WARNING_MESSAGE("Positron sessions are enabled but the Positron installation is not valid. "
            "To disable Positron sessions, set enabled=0 in positron.conf.");
      }

      PositronVersion version = PositronVersion();
      if (isValidInstall && !version.isValid())
      {
         return Error(boost::system::errc::invalid_argument,
                      "Invalid Positron version specified. Please specify a 4-part version number (e.g., " + PositronVersion::DEFAULT_VERSION + ")",
                      ERROR_LOCATION);
      }
      
      LOG_INFO_MESSAGE("Detected Positron version " + version.toStr());

      // if the user data dir starts with "$HOME", replace it with ~
      // typically we don't perform this replacement, but this is an exception because
      // the arument is passed to code server which performs the explansion
      if (options().userDataDir().find("$HOME") == 0)
         options().setUserDataDir("~" + options().userDataDir().substr(5));

      // TODO: we'll need proxy handling later.
      http::AsyncUriHandlerFunction authFunc = &handleInvalidAuth;
      uri_handlers::addProxyHandler("/positron", auth::secureAsyncHttpHandler(session_proxy::proxyPositronRequest,
                                                                            authFunc,
                                                                            true,
                                                                            true));

      auto timeout_minutes = boost::posix_time::minutes(static_cast<int>(options().sessionTimeoutKillHours() * 60.0));
      int idleCheckMinutes = 5;
      boost::posix_time::minutes schedulerInterval(idleCheckMinutes);
      if (timeout_minutes.total_seconds() == 0)
         LOG_INFO_MESSAGE("Positron session idle timeout not set. Sessions will not timeout due to inactivity.");
      else {
         LOG_INFO_MESSAGE("Positron idle timeout set to " + std::to_string(options().sessionTimeoutKillHours()) + " hours.");
      session_rpc::addPeriodicCommand(boost::shared_ptr<PeriodicCommand>(
         new PeriodicCommand(schedulerInterval,
                              boost::bind(code_server::checkSessionTimeouts, timeout_minutes, code_server::Product::Positron),
                              true)));
      }
   }

   return Success();
}

} // namespace positron
} // namespace server
} // namespace rstudio
