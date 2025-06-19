/*
 * ServerOptionsOverlay.cpp
 *
 * Copyright (C) 2022 by Posit Software, PBC
 *
 * Unless you have received this program directly from Posit Software pursuant
 * to the terms of a commercial license agreement with Posit Software, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

#include <server/ServerOptionsOverlay.gen.hpp>

#include <iostream>

#include <boost/regex.hpp>
#include <boost/format.hpp>
#include <boost/algorithm/string/trim.hpp>

#include <shared_core/FilePath.hpp>
#include <shared_core/SafeConvert.hpp>
#include <core/FileSerializer.hpp>
#include <core/http/Util.hpp>
#include <core/http/URL.hpp>
#include <core/Result.hpp>

#include <core/SocketRpc.hpp>
#include <core/http/Ssl.hpp>
#include <core/system/Environment.hpp>
#include <core/system/System.hpp>
#include <core/system/Xdg.hpp>

#include <server/ServerPaths.hpp>
#include <server/ServerOptions.hpp>
#include <server/ServerOptionsOverlay.hpp>

#include <server_core/ServerDatabase.hpp>

#include <session/SessionOptionsOverlay.hpp>

#include <monitor/audit/AuditConstants.hpp>
#include "ppm/PPMClient.hpp"

#include "admin/include/admin/AdminConstants.hpp"
#include "saml_auth/SAMLConstants.hpp"
#include "monitor/MonitorConstants.hpp"
#include "load_balancer/LoadBalancer.hpp"
#include "databricks/ServerDatabricksAuth.hpp"

#include "ServerJobLauncher.hpp"
#include "server-config.h"

#include <server/vscode/VSCode.hpp>

#include <server_core/ServerLicense.hpp>

#define kSessionSslCertAuthorityKey "session-ssl-cert-authority-key"
#define kMinUserProvisioningUid 1000

using namespace rstudio::core;
using namespace rstudio::server::ppm;

namespace rstudio {
namespace server {

namespace {

std::string kLoadBalanceWorkspacesEnvVar = "PWB_LOAD_BALANCE_WORKSPACES";

bool s_loadBalanceWorkspaces = false;

// stores entries indicating if a particular option has not been changed from its default
std::map<std::string, bool> s_defaultedOptions;

bool validateSslPathOption(const std::string& name, std::string* pErrMsg)
{
   FilePath path = getServerPathOption(name);
   if (path.isEmpty())
   {
      *pErrMsg = "Required option '" + name + "' not specified";
      return false;
   }

   if (!path.exists())
   {
      *pErrMsg = "Specified '" + name + "' file not found (" +
                  path.getAbsolutePath() + ")";
      return false;
   }

   return true;
}

void resolveOptionsDefaults(std::map<std::string, std::string>& overlayOptions)
{
   if (getServerStringOption(kAuditRSessions) == kDefaultOptionValue)
   {
      overlayOptions[kAuditRSessions] = "0";
      s_defaultedOptions.insert({kAuditRSessions, true});
   }

   if (getServerStringOption(kAuthPamSessionsEnabled) == kDefaultOptionValue)
   {
      bool launcherSessions = getServerBoolOption(kLauncherSessionsEnabled);
      overlayOptions[kAuthPamSessionsEnabled] = launcherSessions ? "0" : "1";
      s_defaultedOptions.insert({kAuthPamSessionsEnabled, true});
   }

   if (getServerStringOption(kAuditedJobsPrivateKeyPath) == kDefaultAuditedJobsPrivateKeyPath) {
      overlayOptions[kAuditedJobsPrivateKeyPath] = kDefaultAuditedJobsPrivateKeyPath;
      s_defaultedOptions.insert({kAuditedJobsPrivateKeyPath, true});
   }

   if (getServerStringOption(kAuditedJobsPublicKeyPaths) == kDefaultAuditedJobsPublicKeyPaths) {
      overlayOptions[kAuditedJobsPublicKeyPaths] = kDefaultAuditedJobsPublicKeyPaths;
      s_defaultedOptions.insert({kAuditedJobsPublicKeyPaths, true});
   }

   if (getServerStringOption(kPositPackageManagerApiKeyPath) == kDefaultPositPackageManagerApiKeyPath) {
      overlayOptions[kPositPackageManagerApiKeyPath] = kDefaultPositPackageManagerApiKeyPath;
      s_defaultedOptions.insert({kPositPackageManagerApiKeyPath, true});
   }
}

} // anonymous namespace

FilePath getServerPathOption(const std::string& name)
{
   std::string optionValue = server::options().getOverlayOption(name);
   FilePath pathOption(optionValue);
   if (pathOption.isEmpty())
      return FilePath();

   if (pathOption.exists())
   {
      Error error = core::system::realPath(optionValue, &pathOption);
      if (error)
      {
         error.addProperty("path", optionValue);
         LOG_ERROR(error);
      }
   }

   return pathOption;
}


std::string getServerStringOption(const std::string& name)
{
   return boost::algorithm::trim_copy(server::options().getOverlayOption(name));
}

bool getServerBoolOption(const std::string& name)
{
   std::string optionValue = server::options().getOverlayOption(name);
   return boost::algorithm::trim_copy(optionValue) == "1";
}

int getServerIntOption(const std::string& name, int defaultValue)
{
   std::string optionValue = server::options().getOverlayOption(name);
   boost::algorithm::trim(optionValue);
   return safe_convert::stringTo<int>(optionValue, defaultValue);
}

bool isOptionDefault(const std::string& name)
{
   const auto& iter = s_defaultedOptions.find(name);

   if (iter == s_defaultedOptions.end())
      return false;

   return iter->second;
}

// Using session ssl if either a cert is specified or the option is set
bool isSessionSslEnabled(const bool isVSCode)
{
   // Disable SSL with code-server 3.9.3 sessions due to a code-server bug in that version
   if (isVSCode && vscode::codeServerVersion().disableSSL())
      return false;
   if (!server::options().getOverlayOption(kSessionSslCertPath).empty())
      return true;
   return getServerBoolOption(kSessionSslEnabled);
}

bool useSessionSslAutoCert()
{
   return getServerBoolOption(kSessionSslEnabled) && server::options().getOverlayOption(kSessionSslCertPath).empty();
}

std::string getSessionSslCertAuthority()
{
   return server::options().getOverlayOption(kSessionSslCertAuthorityKey);
}

std::string getSessionSslVerifyAddress()
{
   return useSessionSslAutoCert() ? kServerSessionSslCertCommonName : std::string();
}

bool Options::validateOverlayOptions(std::string* pErrMsg,
                                     std::ostream& osWarnings)
{
   // make sure we use rsession-run instead of rsession for Pro
   rsessionPath_ = "rsession-run";

   resolveOptionsDefaults(overlayOptions_);


   bool sslEnabled = getServerBoolOption(kSslEnabled);
   if (sslEnabled)
   {
      if (!validateSslPathOption(kSslCertificate, pErrMsg))
         return false;

      if (!validateSslPathOption(kSslCertificateKey, pErrMsg))
         return false;

      LOG_INFO_MESSAGE("Server ssl is enabled");

      // Since SSL is enabled, check to see if Launcher is also enabled,
      // if so check that the launcher-sessions-callback-address is https,
      // Otherwise emit a warning highlighting the potential problem
      if (getServerBoolOption(kLauncherSessionsEnabled) && 
         !(getServerStringOption(kLauncherSessionsCallbackAddress).substr(0, 5) == "https"))
      {
         LOG_WARNING_MESSAGE("Server SSL is enabled, but the launcher-sessions-callback-address is not an 'https' address. Some features may not work, such as Workbench Jobs and Project Sharing. Consider changing launcher-sessions-callback-address to an 'https' address in rserver.conf");
      }

      http::ssl::validateSelfSignedCertificate(getServerPathOption(kSslCertificate));
   }

   if (!server::options().getOverlayOption(kSessionSslCertPath).empty())
   {
      if (server::options().getOverlayOption(kSessionSslCertKeyPath).empty())
      {
         *pErrMsg = "The " + std::string(kSessionSslCertPath) + " option must be specified with " + std::string(kSessionSslCertKeyPath);
         return false;
      }

      LOG_INFO_MESSAGE("Session ssl is enabled with cert-path: " + server::options().getOverlayOption(kSessionSslCertPath));
   }
   else if (!server::options().getOverlayOption(kSessionSslCertKeyPath).empty())
   {
      *pErrMsg = "The " + std::string(kSessionSslCertKeyPath) + " option must be specified with " + std::string(kSessionSslCertPath);
      return false;
   }
   else if (getServerBoolOption(kSessionSslEnabled))
      LOG_INFO_MESSAGE("Session ssl is enabled with auto certs");
   else
      LOG_INFO_MESSAGE("Session ssl is disabled");

   core::FilePath certAuthPath = getServerPathOption(kSessionSslCertAuthorityPath);
   if (!certAuthPath.isEmpty())
   {
      if (!certAuthPath.exists())
      {
         *pErrMsg = "The path for " + std::string(kSessionSslCertAuthorityPath) + ":" + certAuthPath.getAbsolutePath() + " does not exist";
         return false;
      }
      std::string sslCertAuthority;
      core::Error error = core::readStringFromFile(certAuthPath, &sslCertAuthority);
      if (error)
      {
         *pErrMsg = error.asString();
         return false;
      }
      overlayOptions_[kSessionSslCertAuthorityKey] = sslCertAuthority;
      if (server::options().getOverlayOption(kSessionSslCertPath).empty())
      {
         *pErrMsg = "The option: " + std::string(kSessionSslCertAuthorityPath) + " - not allowed unless also setting: " + std::string(kSessionSslCertPath);
         return false;
      }
   }

   if (getServerBoolOption(kSpdyEnabled))
   {
      osWarnings <<
        "The " << std::string(kSpdyEnabled) << " option is no longer supported "
        "(the SPDY protocol has been deprecated in most browsers)." << std::endl;
   }

   // ensure that options not supported with load balancing aren't specified
   if (load_balancer::isLoadBalanced())
   {
      // not supported because the RSA public/private key is not shared state
      authEncryptPassword_ = false;

      if (getServerStringOption(kSharedStoragePath).empty())
      {
         *pErrMsg =
           "The " + std::string(kSharedStoragePath) + " option must be specified in a "
           "load balanced configuration.";
         return false;
      }
   }
   else if (getServerStringOption(kSharedStoragePath).empty())
   {
      // in non load balanced configurations, populate the shared storage path
      // with a default
      setOverlayOption(kSharedStoragePath,
                       std::string("/var/lib/rstudio-server/shared-storage"));
   }

   // verify that only one type of custom auth is in effect
   if (getServerBoolOption(kAuthProxy) &&
       getServerBoolOption(kAuthGoogleAccounts))
   {
      *pErrMsg =
         "You have specified two types of custom authentication scheme (" +
         std::string(kAuthProxy) + " and " + std::string(kAuthGoogleAccounts) +
         "). Only one custom authentication scheme can be enabled.";
      return false;
   }
   if (getServerBoolOption(kAuthSaml) &&
       getServerBoolOption(kAuthGoogleAccounts))
   {
      *pErrMsg =
         "You have specified two types of custom authentication scheme (" +
         std::string(kAuthSaml) + " and " + std::string(kAuthGoogleAccounts) +
         "). Only one custom authentication scheme can be enabled.";
      return false;
   }
   if (getServerBoolOption(kAuthProxy) &&
       getServerBoolOption(kAuthSaml))
   {
      *pErrMsg =
         "You have specified two types of custom authentication scheme (" +
         std::string(kAuthProxy) + " and " + std::string(kAuthSaml) +
         "). Only one custom authentication scheme can be enabled.";
      return false;
   }
   if (getServerBoolOption(kAuthProxy) &&
       getServerBoolOption(kAuthOpenId))
   {
      *pErrMsg =
         "You have specified two types of custom authentication scheme (" +
         std::string(kAuthProxy) + " and " + std::string(kAuthOpenId) +
         "). Only one custom authentication scheme can be enabled.";
      return false;
   }
   if (getServerBoolOption(kAuthOpenId) &&
       getServerBoolOption(kAuthGoogleAccounts))
   {
      *pErrMsg =
         "You have specified two types of custom authentication scheme (" +
         std::string(kAuthOpenId) + " and " + std::string(kAuthGoogleAccounts) +
         "). Only one custom authentication scheme can be enabled.";
      return false;
   }
   if (getServerBoolOption(kAuthOpenId) &&
       getServerBoolOption(kAuthSaml))
   {
      *pErrMsg =
         "You have specified two types of custom authentication scheme (" +
         std::string(kAuthOpenId) + " and " + std::string(kAuthSaml) +
         "). Only one custom authentication scheme can be enabled.";
      return false;
   }

   // if proxy auth is enabled then verify it has all required settings
   if (getServerBoolOption(kAuthProxy))
   {
      if (getServerStringOption(kAuthProxySignInUrl).empty())
      {
         *pErrMsg =
            "The " + std::string(kAuthProxy) + " option"
            " requires that the " + std::string(kAuthProxySignInUrl) +
            " option also be specified.";
         return false;
      }
   }

   std::string samlNameIdFormat = getServerStringOption(kAuthSamlSpNameIdFormat);
   if (samlNameIdFormat != "" &&
       samlNameIdFormat != kSamlNameIdFormatUnspecified &&
       samlNameIdFormat != kSamlNameIdFormatEmailAddress &&
       samlNameIdFormat != kSamlNameIdFormatPersistent &&
       samlNameIdFormat != kSamlNameIdFormatTransient)
   {
      *pErrMsg = "Invalid value for " + std::string(kAuthSamlSpNameIdFormat) +
                 " (must be '" kSamlNameIdFormatUnspecified "', '" kSamlNameIdFormatEmailAddress "', " + 
                 "'" kSamlNameIdFormatPersistent "' , or '" kSamlNameIdFormatTransient "')";
      return false;
   }

   std::string samlSsoInitiation = getServerStringOption(kAuthSamlSsoInitiation);
   if (samlSsoInitiation != "" &&
       samlSsoInitiation != kSamlSsoInitiationIdp &&
       samlSsoInitiation != kSamlSsoInitiationSp)
   {
      *pErrMsg = "Invalid value for " + std::string(kAuthSamlSsoInitiation) +
                 " (must be '" kSamlSsoInitiationIdp "' or '" kSamlSsoInitiationSp "')";
      return false;
   }

   std::string samlRequestSigning = getServerStringOption(kAuthSamlSpRequestSigningMethod);
   if (samlRequestSigning != "" &&
       samlRequestSigning != kSamlRequestSigningSha1 &&
       samlRequestSigning != kSamlRequestSigningSha256 &&
       samlRequestSigning != kSamlRequestSigningSha512)
   {
      *pErrMsg = "Invalid value for " + std::string(kAuthSamlSpRequestSigningMethod) +
                 " (must be '" kSamlRequestSigningSha1 "', '" kSamlRequestSigningSha256 "', or '" kSamlRequestSigningSha512 "')";
      return false;
   }

   // do not allow password forwarding if we are not using pam authentication
   // in this case, we have no passwords to forward, which makes this combination meaningless
   bool pamAuth = !getServerBoolOption(kAuthProxy) &&
                  !getServerBoolOption(kAuthOpenId) &&
                  !getServerBoolOption(kAuthGoogleAccounts) &&
                  !getServerBoolOption(kAuthSaml);
   if (!pamAuth && getServerBoolOption(kAuthPamSessionsUsePassword))
   {
      osWarnings <<
        "The " + std::string(kAuthPamSessionsUsePassword) + " option"
        " requires the use of PAM authentication. Disabling password forwarding." << std::endl;
      setOverlayOption(kAuthPamSessionsUsePassword, false);
   }

   // validate that the conditions for using PAM sessions exist, and if
   // they don't then disable PAM sessions
   bool usePamSessions = getServerBoolOption(kAuthPamSessionsEnabled);
   if (usePamSessions)
   {
      // get the pam profile path
      std::string pamProfile = getServerStringOption(kAuthPamSessionsProfile);
      FilePath pamProfilePath = FilePath("/etc/pam.d").completeChildPath(pamProfile);

      // ensure that the profile exists
      if (!pamProfilePath.exists())
      {
         osWarnings <<
           "The " + std::string(kAuthPamSessionsEnabled) + " option"
           " requires the PAM profile " + pamProfilePath.getAbsolutePath() +
           " however that profile does not exist. Disabling support for"
           " PAM sessions." << std::endl;
         setOverlayOption(kAuthPamSessionsEnabled, false);
      }
      else
      {
         // if we aren't explicitly using passwords then ensure that we
         // contains auth sufficient pam_rootok.so
         if (!getServerBoolOption(kAuthPamSessionsUsePassword))
         {
            std::string contents;
            Error error = core::readStringFromFile(pamProfilePath, &contents);
            if (!error)
            {
               boost::regex re("^\\s*auth\\s+sufficient\\s+pam_rootok\\.so");
               if (!boost::regex_search(contents, re))
               {
                  osWarnings <<
                    "The " + std::string(kAuthPamSessionsEnabled) + " option"
                    " requires that PAM profile " + pamProfilePath.getAbsolutePath() +
                    " contain an auth directive that allows root to authenticate" +
                    " users without a password (pam_rootok.so). This directive" +
                    " was not found so PAM sessions have been disabled."
                    << std::endl;
                  setOverlayOption(kAuthPamSessionsEnabled, false);
               }
            }
            else
            {
               LOG_ERROR(error);
            }
         }
      }
   }

   // validate that integers were provided for monitor options
   int graphitePort = getServerIntOption(kMonitorGraphitePort,
                                         kMonitorDefaultGraphitePort);
   if (graphitePort <= 0)
   {
      *pErrMsg = "Invalid value for " + std::string(kMonitorGraphitePort) +
                 " (must be an integer)";
      return false;
   }

   // see if there is a file with the kAuthProxyUserHeader value in
   // it (this would take precedence over the option)
   FilePath secureUserHeaderPath = core::system::xdg::findSystemConfigFile(
         "secure proxy header", "secure-proxy-user-header");
   if (secureUserHeaderPath.exists())
   {
      std::string headerName;
      Error error = core::readStringFromFile(secureUserHeaderPath, &headerName);
      if (!error)
      {
         // set the header name
         headerName = boost::algorithm::trim_copy(headerName);
         setOverlayOption(kAuthProxyUserHeader, headerName);
      }
      else
      {
         LOG_ERROR(error);
      }
   }

   std::string auditRConsole = getServerStringOption(kAuditRConsole);
   if (auditRConsole != "" &&
       auditRConsole != kAuditRConsoleNone &&
       auditRConsole != kAuditRConsoleInput &&
       auditRConsole != kAuditRConsoleAll)
   {
      *pErrMsg = "Invalid value for " + std::string(kAuditRConsole) +
                 " (must be 'none', 'input', or 'all')";
      return false;
   }


   // validate that integers were provided for audit options
   int consoleLimitMb = getServerIntOption(kAuditRConsoleUserLimitMb,
                                           kAuditRConsoleUserLimitMbDefault);
   if (consoleLimitMb < 0)
   {
      *pErrMsg = "Invalid value for " + std::string(kAuditRConsoleUserLimitMb) +
                 " (specify 0 for no limit or a positive integer to enforce a limit)";
      return false;
   }

   // validate that integers were provided for audit options
   int sessionsLimitMb = getServerIntOption(kAuditRSessionsLimitMb,
                                            kAuditRSessionsLimitMbDefault);
   if (sessionsLimitMb < 0)
   {
      *pErrMsg = "Invalid value for " + std::string(kAuditRSessionsLimitMb) +
                 " (specify 0 for no limit or a positive integer to enforce a limit)";
      return false;
   }

   // verify the audit R console format
   std::string auditRConsoleFormat = getServerStringOption(kAuditRConsoleFormat);
   if (auditRConsoleFormat != kAuditFormatCsv &&
       auditRConsoleFormat != kAuditFormatJson)
   {
      boost::format fmt("Invalid value for %1% (must be either %2% or %3%)");
      *pErrMsg = boost::str(fmt % kAuditRConsoleFormat
                                % kAuditFormatCsv
                                % kAuditFormatJson);
      return false;
   }

   std::string auditRSessionsFormat = getServerStringOption(kAuditRSessionsFormat);
   if (auditRSessionsFormat != kAuditFormatCsv &&
       auditRSessionsFormat != kAuditFormatJson)
   {
      boost::format fmt("Invalid value for %1% (must be either %2% or %3%)");
      *pErrMsg = boost::str(fmt % auditRSessionsFormat
                                % kAuditFormatCsv
                                % kAuditFormatJson);
      return false;
   }

   // compression isn't currently available so turn it off and warn if it's specified
   if (getServerBoolOption(kAuditRConsoleCompress))
   {
      setOverlayOption(kAuditRConsoleCompress, false);
      osWarnings << "The " << std::string(kAuditRConsoleCompress) <<
                    " option is not available. Please remove it" <<
                    " from your config file." << std::endl;
   }

   // it's acceptable to configure the server without shared storage, so only
   // validate the path if one was provided
   std::string sharedStorageDir = getServerStringOption(kSharedStoragePath);
   if (!sharedStorageDir.empty())
   {
      FilePath sharedStoragePath(sharedStorageDir);
      if (!sharedStoragePath.exists())
      {
         // attempt to create the shared storage path if it doesn't exist
         Error error = sharedStoragePath.ensureDirectory();
         if (error)
         {
            *pErrMsg = "Specified '" kSharedStoragePath "' directory (" +
                       sharedStorageDir + ") does not exist and could not be "
                       "created: " + error.getSummary();
            return false;
         }
      }

      // validate permissions on shared storage path
      struct stat st;
      if (::stat(sharedStoragePath.getAbsolutePath().c_str(), &st) == -1)
      {
         *pErrMsg = "Could not determine permissions on specified '"
                   kSharedStoragePath "' directory (" +
                    sharedStorageDir + "): " +
                    systemError(errno, ERROR_LOCATION).getSummary();
         return false;
      }

      // check to see if the folder has the correct permissions (access for all
      // users, and the sticky bit)
      unsigned desiredMode = S_IRWXU | S_IRWXG | S_IRWXO | S_ISVTX;
      if ((st.st_mode & desiredMode) != desiredMode)
      {
         // if it doesn't, try to change them
         Error error = sharedStoragePath.changeFileMode(core::FileMode::ALL_READ_WRITE_EXECUTE, true);
         if (error)
         {
            *pErrMsg = "Specified '" kSharedStoragePath "' directory (" +
                       sharedStorageDir + ") must have read, write, and "
                       "execute permissions for all users, and the sticky "
                       "bit set.";
            return false;
         }
      }
   }

   // fixup revocation list default path
   if (server::options().authRevocationListDir() == server::options().serverDataDir())
   {
      // the default location was specified - the default for pro
      // should be the shared storage path, but only if it's defined
      if (!sharedStorageDir.empty())
         server::options().authRevocationListDir_ = sharedStorageDir;
   }

   // check appropriate usage of revocation list in load balanced environment
   if (!server::options().authRevocationListDir().isWithin(FilePath(sharedStorageDir)) &&
       load_balancer::isLoadBalanced())
   {
      LOG_WARNING_MESSAGE("auth-revocation-list-dir should be within the shared storage path "
                          "when load balancing is enabled. Otherwise, ensure it is mounted to "
                          "some commond network storage that is accessible by all server processes "
                          "or authorization will not work correctly.");
   }

   // validation of launcher settings
   std::string launcherAddress = getServerStringOption(kLauncherAddress);
   if (getServerBoolOption(kLauncherSessionsEnabled))
   {
      if (launcherAddress.empty())
      {
         *pErrMsg = kLauncherAddress " must be specified when using Launcher sessions";
         return false;
      }

      // forcefully enable the home page since that is the preferred way
      // for users to start Launcher sessions
      if (!getServerBoolOption(kServerUserHomePage))
      {
         LOG_WARNING_MESSAGE("Home page support is required for Launcher sessions "
                             "so it has automatically been enabled.");
         overlayOptions_[kServerUserHomePage] = "1";
      }

      // forcefully enable multiple sessions
      if (!getServerBoolOption(kServerMultiSession))
      {
         LOG_WARNING_MESSAGE("Multi session support is required for Launcher sessions "
                             "so it has automatically been enabled.");
         overlayOptions_[kServerMultiSession] = "1";
      }

      // do not allow creation of container user if running containers as root
      // (this configuration combination does not make sense)
      if (getServerBoolOption(kLauncherSessionsContainerRunAsRoot) &&
          getServerBoolOption(kLauncherSessionsCreateContainerUser))
      {
         *pErrMsg = "Cannot combine options " kLauncherSessionsContainerRunAsRoot
                    " and " kLauncherSessionsCreateContainerUser;
         return false;
      }

      // spit out warning if running containers as root
      if (getServerBoolOption(kLauncherSessionsContainerRunAsRoot))
      {
         osWarnings <<
            "It is recommended not to run containers as root. Only do this if you know "
            "what you are doing, or only in experimental cases. In most cases, it is desirable "
            "to run containers as the launching user." << std::endl;
      }

      // disable PAM logins if SSL is not used with the launcher while password forwarding is in place
      // without SSL it is not safe to forward the password into the Launcher session
      // as it could be sniffed over the network
      if (getServerBoolOption(kAuthPamSessionsEnabled) &&
          getServerBoolOption(kAuthPamSessionsUsePassword) &&
          !getServerBoolOption(kLauncherUseSsl) && !job_launcher::isLauncherLocal())
      {
         osWarnings <<
           "The " << std::string(kAuthPamSessionsEnabled) << " option"
           " cannot be used without the " << std::string(kLauncherUseSsl) <<
           " option or a launcher-address that's on the same node. This protects encrypted user passwords required to start a PAM session that does not allow root impersonation. Disabling PAM sessions." << std::endl;
         setOverlayOption(kAuthPamSessionsEnabled, false);
      }
   }

   if (!launcherAddress.empty())
   {
      bool isIpAddress = http::util::isIpAddress(launcherAddress);
      std::string port = getServerStringOption(kLauncherPort);

      if (isIpAddress && port.empty())
      {
         *pErrMsg = "IP Address specified for launcher address but no port was specified.";
         return false;
      }

      if (port.empty() && getServerBoolOption(kLauncherUseSsl))
      {
         *pErrMsg = "Launcher SSL connections can only be used over TCP/IP";
         return false;
      }
   }

   if (getServerBoolOption(kServerProjectSharing))
   {
      if (!core::system::realUserIsRoot())
      {
         // warn if trying to use project sharing without privilege
         LOG_WARNING_MESSAGE("Privilege (root access) is required for project sharing "
                              "so it has automatically been disabled.");
         overlayOptions_[kServerProjectSharing] = "0";
      }
   }

   // disable project sharing if we don't have privilege
   //

   // currently, there is no way to cleanly propagate errors after daemonization through
   // init systems, such that failure to initialize the process reports the error cleanly
   // through status commands (such as systemctl status rstudio-server.service)
   //
   // because of this, and the fact that we now require PostgreSQL database connections
   // for load balanced configurations in 1.4, we specifically check for this before
   // daemonizing here so the user can get a clearer error message if that occurs, without
   // having to look at journalctl or syslog messages
   //
   // see https://github.com/rstudio/rstudio-pro/issues/2214
   if (load_balancer::isLoadBalanced() &&
       server_core::database::getConfiguredDriver(server::options().databaseConfigFile()) != database::Driver::Postgresql)
   {
      *pErrMsg = "Load balancing is configured but no PostgreSQL "
                 "database specified. You must configure a PostgreSQL "
                 "database when using load balancing - see "
                 "https://www.rstudio.org/links/rsp_upgrade_database for more information.";
      return false;
   }

   //  Warn when using user provisioning without SSO.
   if (getServerBoolOption(kUserProvisioningEnabled) &&
       !(getServerBoolOption(kAuthSaml) || getServerBoolOption(kAuthOpenId)))
   {
      LOG_WARNING_MESSAGE(
         "The user-provisioning-enabled setting is intended for use with "
         "auth-openid=1 or auth-saml=1 and a supported Single Sign-on provider. "
         "Without a Single Sign-on provider in place, users will have to be "
         "created using the SCIM API directly.");
   }

   // Prevent user provisioning from generating UIDs in the system range.
   if (getServerIntOption(kUserProvisioningStartUid,
                          kMinUserProvisioningUid) < kMinUserProvisioningUid)
   {
      LOG_WARNING_MESSAGE(
         "The user-provisioning-start-uid option must be a set to a value "
         "greater or equal to " + std::to_string(kMinUserProvisioningUid) +
         ". Disabling user provisioning.");
      overlayOptions_[kUserProvisioningEnabled] = "0";
   }

   if (getServerBoolOption(kUserProvisioningRegisterOnFirstLogin) &&
       !getServerBoolOption(kUserProvisioningEnabled))
   {
      LOG_WARNING_MESSAGE(
          "The " + std::string(kUserProvisioningRegisterOnFirstLogin) +
          " option cannot be used without the " +
          std::string(kUserProvisioningEnabled) + " option. Disabling " +
          std::string(kUserProvisioningRegisterOnFirstLogin) + ".");
      setOverlayOption(kUserProvisioningRegisterOnFirstLogin, false);
   }

   // Experimental config option to allow rworkspaces to always run on the rserver node (i.e.
   // may start more than one rworkspaces if not using sticky balancing)
   if (core::system::getenv(kLoadBalanceWorkspacesEnvVar) == "true")
   {
      LOG_INFO_MESSAGE("Enabling the load balancing of rworkspaces from env var: " + kLoadBalanceWorkspacesEnvVar);
      s_loadBalanceWorkspaces = true;
   }


   // validate session hook options.
   boost::regex shellName("[:]");
   std::string sessionHookPath = getServerStringOption(kSessionHooksPath);
   if (sessionHookPath.empty()) {
      *pErrMsg = "Session hook path must not be empty.";
   }
   if (sessionHookPath == "/") {
      *pErrMsg = "Session hook path must not be '/'.";
   }
   if (!boost::regex_match(sessionHookPath, shellName))
   {
      *pErrMsg = "Session hook path must not include ':'.";
   }

   std::string sessionHooksStart = getServerStringOption(kSessionHooksStart);
   if (!boost::regex_match(sessionHooksStart, shellName))
   {
      *pErrMsg = "Session start hook must not include ':'.";
   }
   std::string sessionHooksStop = getServerStringOption(kSessionHooksStop);
   if (!boost::regex_match(sessionHooksStop, shellName))
   {
      *pErrMsg = "Session stop hook must not include ':'.";
   }

   // validate audited job private key path
   if (!isOptionDefault(kAuditedJobsPrivateKeyPath)) {
      FilePath auditedJobSigningKey = getServerPathOption(kAuditedJobsPrivateKeyPath);
      if (auditedJobSigningKey.exists())
      {
         LOG_DEBUG_MESSAGE("Audited jobs private key path found " + auditedJobSigningKey.getAbsolutePath());
      } else {
         LOG_ERROR_MESSAGE("Value for audited-jobs-private-key-paths does not exist");
         *pErrMsg = "Value audited-jobs-private-key-paths does not exist";
         return false;
      }
   }
  

   // validate audited jobs public key paths
   boost::optional<core::FilePath> ppmKeyPath = boost::none;
   if (!isOptionDefault(kAuditedJobsPublicKeyPaths))
   {
      // split the public key paths by comma
      std::string auditedJobPublicKeys = getServerStringOption(kAuditedJobsPublicKeyPaths);
      std::vector<std::string> publicKeyPaths;
      boost::split(publicKeyPaths, auditedJobPublicKeys, boost::is_any_of(","));
      for (const auto& publicKeyPath : publicKeyPaths)
      {
         FilePath publicKeyFilePath(publicKeyPath);
         if (!publicKeyFilePath.exists())
         {
            LOG_ERROR_MESSAGE("Audited jobs public key path " + publicKeyFilePath.getAbsolutePath() + " does not exist");
            return false;
         } 
      }
      LOG_DEBUG_MESSAGE("Audited jobs public key paths found " + auditedJobPublicKeys);

      // validate the PPM API key
      FilePath auditedJobSigningKey = getServerPathOption(kPositPackageManagerApiKeyPath);
      if (auditedJobSigningKey.exists())
      {
         ppmKeyPath = auditedJobSigningKey;
         LOG_DEBUG_MESSAGE("PPM API key path found " + auditedJobSigningKey.getAbsolutePath());
      } 
      else if (!isOptionDefault(kPositPackageManagerApiKeyPath)) 
      {
         LOG_ERROR_MESSAGE("PPM API key path does not exist: " + auditedJobSigningKey.getAbsolutePath());
         *pErrMsg = "Value PPM API key path does not exist";
         return false;
      }
   }

   // validate that if the ppm url is set we can reach the ppm instance.
   if (getServerStringOption(kPositPackageManagerUrl) != "")
   {
      std::string ppmUrl = getServerStringOption(kPositPackageManagerUrl);
      http::URL url(ppmUrl);
      if (!url.isValid())
      {
         *pErrMsg = "posit-package-manager-url is not a valid url " + ppmUrl;
         return false;
      }

      // check the status handler to see if we can reach the PPM instance
      core::Result<PPMClient> maybePPMClient = ppmClient(ppmUrl, ppmKeyPath);
      if (!maybePPMClient)
      {
         *pErrMsg = "Error creating client from and posit-package-manager-url and posit-package-manager-api-key-path: " + maybePPMClient.error().getMessage();
         return false;
      }

      PPMClient& ppmClient = maybePPMClient.value();
      core::Result<bool> maybeStatusCheck = ppmClient.statusCheck();
      if(!maybeStatusCheck) {
         *pErrMsg = "Error checking the status of Posit Package Manager. posit-package-manager-url=" + ppmUrl + ": " + maybeStatusCheck.error().getSummary();
         return false;
      }
      else if (!maybeStatusCheck.value())
      {
         // if the status check failed, then we cannot use the PPM instance
         // so return an error
         *pErrMsg =  "Status check for Posit Package Manager failed. posit-package-manager-url=" + ppmUrl;
         return false;
      }
      
      LOG_DEBUG_MESSAGE("Using Posit Package Manager at: " + ppmUrl);
   }
    
   return true;
}

void Options::resolveOverlayOptions()
{
   resolvePath(installPath_,
               &overlayOptions_[kServerDbMigratePathOption]);
   resolvePath(installPath_,
               &overlayOptions_[kServerNginxPathOption]);
   resolvePath(installPath_,
               &overlayOptions_[kServerNginxConfTemplatePathOption]);
   resolvePath(installPath_,
               &overlayOptions_[kServerNginxConfPathOption]);
   resolvePath(installPath_,
               &overlayOptions_[kServerUpstreamVersionPathOption]);
   resolvePath(installPath_,
               &overlayOptions_[kServerLicenseManagerPath]);
   resolvePath(installPath_,
               &overlayOptions_[kServerBalancerPath]);
   resolvePath(installPath_,
               &overlayOptions_[kServerWorkspacesPath]);
   resolvePath(installPath_,
               &overlayOptions_[kWorkspacesWwwPath]);
   resolvePath(installPath_,
               &overlayOptions_[kUserServicePath]);
   resolvePath(installPath_,
               &overlayOptions_[kFilebasePath]);
   resolvePath(installPath_,
               &overlayOptions_[kAuthOpenIdBinPath]);
   resolvePath(installPath_,
               &overlayOptions_[kAuthSamlBinPath]);
   resolvePath(installPath_,
               &overlayOptions_[kAdminPath]);
   resolvePath(installPath_,
               &overlayOptions_[kAdminWwwPath]);
   resolvePath(installPath_,
               &overlayOptions_[kLauncherPath]);
   resolvePath(installPath_,
               &overlayOptions_[kLauncherWwwPath]);
   resolvePath(installPath_,
               &overlayOptions_[kMonitorPath]);
   resolvePath(installPath_,
               &overlayOptions_[kSslCertificate]);
   resolvePath(installPath_,
               &overlayOptions_[kSslCertificateKey]);
   resolvePath(installPath_,
               &overlayOptions_[kSharedStoragePath]);
   resolvePath(installPath_,
               &overlayOptions_[kServerAclsHelperPath]);
   resolvePath(installPath_,
               &overlayOptions_[kServerSessionReaperPath]);
   resolvePath(installPath_,
               &overlayOptions_[kPwbSupervisorPath]);
   resolvePath(installPath_,
               &overlayOptions_[kWorkbenchAdminPath]);
}

std::string Options::gwtPrefix() const
{
   if (getServerBoolOption(kServerMultiSession))
      return "../../";
   else
      return "";
}

void sessionProcessConfigOverlay(core::system::Options* pArgs,
                                 core::system::Options* pEnvironment)
{
   using namespace job_launcher;

   server::Options& options = server::options();

   // pass along non-wildcard www-frame-origin as tutorial-api-client-origin
   if (!options.wwwFrameOrigin().empty() &&
        options.wwwFrameOrigin() != "none" &&
        options.wwwFrameOrigin() != "same" &&
        options.wwwFrameOrigin() != "any")
   {
      // escape frame origin (can contain spaces for multiple origins)
      pArgs->push_back(std::make_pair("--" kTutorialApiClientOrigin,
           "'" + string_utils::singleQuotedStrEscape(options.wwwFrameOrigin()) + "'"));
   }

   pArgs->push_back(std::make_pair("--" kLauncherAvailable,
         launcherJobsEnabled(JobsEnabledCheck::CHECK_LICENSE) ? "1" : "0"));

   // export important path variables
   pEnvironment->push_back(
            std::make_pair(kServerTmpDirEnvVar, serverTmpDir().getAbsolutePath()));
   pEnvironment->push_back(
            std::make_pair(kServerLocalSocketPathEnvVar, serverLocalSocketPath().getAbsolutePath()));
   pEnvironment->push_back(
            std::make_pair(kMonitorSocketPathEnvVar, monitorSocketPath().getAbsolutePath()));

   // Identify to Databricks that requests are coming from Workbench. This is
   // overridden for non-RStudio IDEs later on, but set here as to apply to both
   // Launcher and non-Laucher configurations.
   //
   // We also allow the hosting platform (e.g. Cloud) to set a global user
   // agent, which we'll then faithfully pass on to the session.
   std::string sparkUA = system::getenv("SPARK_CONNECT_USER_AGENT");
   if (sparkUA.empty())
   {
      sparkUA = "posit-workbench-rstudio";
   }
   pEnvironment->push_back(std::make_pair("SPARK_CONNECT_USER_AGENT", sparkUA));

   // Identify to Snowflake that requests are coming from Workbench.
   pEnvironment->push_back(std::make_pair("SF_PARTNER", "posit_workbench_rstudio"));

   // Even though Workbench-managed Databricks credentials don't work in legacy
   // "RStudio Server Pro" mode, we still want to defer to the server-wide
   // databricks-enabled setting for both legacy and Launcher-backed RStudio Pro
   // sessions.
   pArgs->push_back(std::make_pair("--" kDatabricksEnabled,
                                   databricks::enabled() ? "1" : "0"));

   pArgs->push_back(std::make_pair("--" kAuditedJobsEnabled,
                                   getServerBoolOption(kAuditedJobs) ? "1" : "0"));
}

bool loadBalanceWorkspaces()
{
   return s_loadBalanceWorkspaces;
}

std::string getDefaultInitContainerImageName()
{
   std::string name = "rstudio/workbench-session-init";
   if (std::string(RSTUDIO_BUILD_TYPE) == "Daily") {
      name += "-preview";
   }
   return name;
}

std::string getDefaultInitContainerImageTag()
{
   std::string tag = "jammy-" RSTUDIO_VERSION;
   boost::replace_all(tag, "+", "-");
   if (std::string(RSTUDIO_BUILD_TYPE) == "Daily") {
      // prepend "dev"
      tag = "dev-" + tag;
   }
   return tag;
}

bool usePamSessions()
{
   return getServerBoolOption(kAuthPamSessionsEnabled) &&
          server_core::license::isProfessionalEdition();
}



} // namespace server
} // namespace rstudio
