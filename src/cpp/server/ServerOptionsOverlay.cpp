/*
 * ServerOptionsOverlay.cpp
 *
 * Copyright (C) 2020 by RStudio, PBC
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

#include <iostream>

#include <boost/regex.hpp>
#include <boost/format.hpp>
#include <boost/algorithm/string/trim.hpp>

#include <shared_core/FilePath.hpp>
#include <shared_core/SafeConvert.hpp>
#include <core/FileSerializer.hpp>
#include <core/http/Util.hpp>

#include <core/system/System.hpp>
#include <core/system/Xdg.hpp>
#include <core/SocketRpc.hpp>

#include <server/ServerPaths.hpp>
#include <server/ServerOptions.hpp>
#include <server/ServerOptionsOverlay.hpp>

#include <session/SessionOptionsOverlay.hpp>

#include <monitor/audit/AuditConstants.hpp>

#include "admin/include/admin/AdminConstants.hpp"
#include "saml_auth/SAMLConstants.hpp"
#include "monitor/MonitorConstants.hpp"
#include "load_balancer/LoadBalancer.hpp"

#include "ServerJobLauncher.hpp"

#define kDefaultOptionValue "DEFAULT"

using namespace rstudio::core;

namespace rstudio {
namespace server {

namespace {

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

void Options::addOverlayOptions(
                       boost::program_options::options_description* pVerify,
                       boost::program_options::options_description* pServer,
                       boost::program_options::options_description* pWWW,
                       boost::program_options::options_description* pRSession,
                       boost::program_options::options_description* pAuth,
                       boost::program_options::options_description* pMonitor)
{
   using namespace boost::program_options;

   pVerify->add_options()
      (kVerifyInstallationUserOption,
       value<std::string>(&overlayOptions_[kVerifyInstallationUserOption])
                                           ->default_value(""),
       "run-as user for additional Job Launcher verification")
      (kVerifyInstallationTestOption,
       value<std::string>(&overlayOptions_[kVerifyInstallationTestOption])
                                          ->default_value(""),
       "specific verify-installation test to run, or empty to run all tests");

   pServer->add_options()
      (kServerNginxPathOption,
       value<std::string>(&overlayOptions_[kServerNginxPathOption])
                                          ->default_value("bin/rserver-http"),
       "path to nginx binary")

      (kServerNginxConfTemplatePathOption,
       value<std::string>(&overlayOptions_[kServerNginxConfTemplatePathOption])
                                                   ->default_value("conf"),
       "path to nginx config file templates")

      (kServerNginxConfPathOption,
       value<std::string>(&overlayOptions_[kServerNginxConfPathOption])
                             ->default_value("/var/lib/rstudio-server/conf"),
       "path to nginx config files")
      (kServerNginxLdLibraryPathOption,
       value<std::string>(&overlayOptions_[kServerNginxLdLibraryPathOption])
                               ->default_value(""),
       "ld library path for nginx executable")
      (kServerNginxAccessLog,
       value<std::string>(&overlayOptions_[kServerNginxAccessLog])
                               ->default_value("0"),
       "write http access log to /var/log/rstudio-server")
      (kServerNginxHttpDirectivesPathOption,
       value<std::string>(&overlayOptions_[kServerNginxHttpDirectivesPathOption])
                              ->default_value(core::system::xdg::systemConfigFile(
                                                  "nginx.http.conf").getAbsolutePath()),
       "path to custom nginx http directives")
      (kServerNginxServerDirectivesPathOption,
       value<std::string>(&overlayOptions_[kServerNginxServerDirectivesPathOption])
                              ->default_value(core::system::xdg::systemConfigFile(
                                                  "nginx.server.conf").getAbsolutePath()),
       "path to custom nginx server directives")
      (kServerNginxSiteDirectivesPathOption,
       value<std::string>(&overlayOptions_[kServerNginxSiteDirectivesPathOption])
                              ->default_value(core::system::xdg::systemConfigFile(
                                                  "nginx.site.conf").getAbsolutePath()),
       "path to custom nginx site directives")
      (kServerUpstreamVersionPathOption,
       value<std::string>(&overlayOptions_[kServerUpstreamVersionPathOption])
                               ->default_value("UPSTREAM_VERSION"),
       "path to upstream version file")
      (kServerHealthCheckEnabled,
       value<std::string>(&overlayOptions_[kServerHealthCheckEnabled])
                               ->default_value("0"),
       "allow access to the server health check url")
      (kServerLicenseManagerPath,
       value<std::string>(&overlayOptions_[kServerLicenseManagerPath])
                                ->default_value("bin/license-manager"),
       "path to license manager binary")
      (kServerLicenseType,
       value<std::string>(&overlayOptions_[kServerLicenseType])
                                ->default_value(kLicenseTypeLocal),
       "whether to use remote (floating) or local (activation) licensing")
      (kServerLicenseRetrySeconds, 
       value<std::string>(&overlayOptions_[kServerLicenseRetrySeconds])
                                ->default_value(""),
        "the number of seconds to wait between floating license retries")
      (kServerBalancerPath,
       value<std::string>(&overlayOptions_[kServerBalancerPath])
                                ->default_value("bin/rserver-balancer"),
       "path to custom load balancing script")
      (kServerWorkspacesPath,
       value<std::string>(&overlayOptions_[kServerWorkspacesPath])
                                ->default_value("bin/rworkspaces"),
       "path to rworkspaces binary")
      (kWorkspacesWwwPath,
       value<std::string>(&overlayOptions_[kWorkspacesWwwPath])
                                 ->default_value("www-workspaces"),
       "path for workspaces www files")
      (kServerMultiSession,
       value<std::string>(&overlayOptions_[kServerMultiSession])
                                                 ->default_value("1"),
       "allow multiple sessions per user")
      (kServerRVersionsMultiple,
       value<std::string>(&overlayOptions_[kServerRVersionsMultiple])
                                                  ->default_value("1"),
       "allow use of multiple R versions")
      (kServerProjectSharing,
       value<std::string>(&overlayOptions_[kServerProjectSharing])
                                                  ->default_value("1"),
       "allow project sharing")
      (kServerProjectSharingRootDir,
       value<std::string>(&overlayOptions_[kServerProjectSharingRootDir])
                                                  ->default_value(""),
       "root directory for shared projects in addition to users' own home directories")
      (kServerUserHomePage,
       value<std::string>(&overlayOptions_[kServerUserHomePage])
                                                  ->default_value("1"),
       "show user home page")
      (kServerRVersionsScan,
       value<std::string>(&overlayOptions_[kServerRVersionsScan])
                                                   ->default_value("1"),
       "scan for available R versions on the system")
      (kServerModulesBinPath,
       value<std::string>(&overlayOptions_[kServerModulesBinPath])
                                                 ->default_value(""),
       "path to modules sh init binary")
      (kAdminEnabled,
       value<std::string>(&overlayOptions_[kAdminEnabled])
                                                 ->default_value("0"),
       "allow access to admin")

      (kAdminPath,
       value<std::string>(&overlayOptions_[kAdminPath])
                                          ->default_value("bin/rserver-admin"),
       "path to admin binary")
      (kAdminGroup,
       value<std::string>(&overlayOptions_[kAdminGroup])
                             ->default_value(""),
       "limit admin to users belonging to the specified group")
      (kAdminSuperuserGroup,
       value<std::string>(&overlayOptions_[kAdminSuperuserGroup])
                             ->default_value(""),
       "limit admin superusers to those belonging to the specified group")
      (kAdminWwwPath,
       value<std::string>(&overlayOptions_[kAdminWwwPath])
                                          ->default_value("www-admin"),
       "path to www files for admin application")
      (kAdminMonitorLogUseServerTimeZone,
       value<std::string>(&overlayOptions_[kAdminMonitorLogUseServerTimeZone])
                                          ->default_value("0"),
       "use server time zone when displaying monitor log")
      (kRVersionsPath,
       value<std::string>(&overlayOptions_[kRVersionsPath])
                      ->default_value("/var/lib/rstudio-server/r-versions"),
       "path to file containing list of available r versions")
      (kServerAclsHelperPath,
       value<std::string>(&overlayOptions_[kServerAclsHelperPath])
                                   ->default_value("bin/rserver-acls"),
       "path to ACL helper binary")
      (kServerSessionReaperPath,
       value<std::string>(&overlayOptions_[kServerSessionReaperPath])
                                   ->default_value("bin/rserver-session-reaper"),
       "path to rserver-session-reaper process")
      (kLauncherWwwPath,
       value<std::string>(&overlayOptions_[kLauncherWwwPath])
                                         ->default_value("www-launcher"),
       "path to launcher www files")
      (kLauncherAddress,
       value<std::string>(&overlayOptions_[kLauncherAddress])
                                   ->default_value(""),
       "launcher address (local unix domain socket file or ip address)")
      (kLauncherPort,
       value<std::string>(&overlayOptions_[kLauncherPort])
                                   ->default_value(""),
       "launcher port (if not using unix domain socket)")
      (kLauncherUseSsl,
       value<std::string>(&overlayOptions_[kLauncherUseSsl])
                                   ->default_value("0"),
       "use ssl connection to launcher (if not using unix domain socket)")
      (kLauncherVerifySslCerts,
       value<std::string>(&overlayOptions_[kLauncherVerifySslCerts])
                                   ->default_value("1"),
       "verify certificate when using ssl connection)")
      (kLauncherSessionsEnabled,
       value<std::string>(&overlayOptions_[kLauncherSessionsEnabled])
                                   ->default_value("0"),
       "create new sessions using the Job Launcher")
      (kLauncherDefaultCluster,
       value<std::string>(&overlayOptions_[kLauncherDefaultCluster])
                                   ->default_value(""),
       "default launcher cluster to spawn jobs in")
      (kLauncherSessionsCallbackAddress,
       value<std::string>(&overlayOptions_[kLauncherSessionsCallbackAddress])
                                   ->default_value(""),
       "callback address (hostname, IP, or http url) for Launcher sessions to communicate with rserver")
      (kLauncherSessionsCallbackVerifySslCerts,
       value<std::string>(&overlayOptions_[kLauncherSessionsCallbackVerifySslCerts])
                                   ->default_value("1"),
       "enforce ssl certificate verification for the callback address")
      (kLauncherSessionsContainerImage,
       value<std::string>(&overlayOptions_[kLauncherSessionsContainerImage])
                                   ->default_value(""),
       "container image to use for default-created Launcher sessions")
      (kLauncherSessionsContainerRunAsRoot,
       value<std::string>(&overlayOptions_[kLauncherSessionsContainerRunAsRoot])
                                   ->default_value("0"),
       "whether to run the session containers as root. uses the requesting user's UID if not")
      (kLauncherSessionsCreateContainerUser,
       value<std::string>(&overlayOptions_[kLauncherSessionsCreateContainerUser])
                                   ->default_value("1"),
       "whether to create a user for the container's owner when running Launcher session containers")
      (kLauncherSessionsConnectionTimeoutSeconds,
       value<std::string>(&overlayOptions_[kLauncherSessionsConnectionTimeoutSeconds])
                                   ->default_value("3"),
       "connection timeout when establishing a connection to a Launcher session")
      (kLauncherSessionsClusters,
       value<std::string>(&overlayOptions_[kLauncherSessionsClusters])
                                   ->default_value(""),
       "available clusters for launching interactive sessions (or all launcher clusters if empty)")
      (kLauncherAdhocJobsClusters,
       value<std::string>(&overlayOptions_[kLauncherAdhocJobsClusters])
                                   ->default_value(""),
       "available clusters for launching adhoc jobs (or all launcher clusters if empty)")
      (kLauncherSessionsContainerImages,
       value<std::string>(&overlayOptions_[kLauncherSessionsContainerImages])
                                   ->default_value(""),
       "list of available container images for launching interactive sessions (or all images if empty)")
      (kLauncherAdhocJobsContainerImages,
       value<std::string>(&overlayOptions_[kLauncherAdhocJobsContainerImages])
                                   ->default_value(""),
       "list of available container images for launching ad-hoc jobs (or all images if empty)")
      (kLauncherSessionsForwardContainerEnvironment,
       value<std::string>(&overlayOptions_[kLauncherSessionsForwardContainerEnvironment])
                                  ->default_value("1"),
       "whether or not to forward the existing container environment variables to the session")
      (kLauncherSessionsContainerForwardGroups,
       value<std::string>(&overlayOptions_[kLauncherSessionsContainerForwardGroups])
                                  ->default_value("1"),
       "whether or not to forward the user's supplemental groups to the container");


   pRSession->add_options()
       (kFilebasePath,
        value<std::string>(&overlayOptions_[kFilebasePath])
                                         ->default_value("bin/filebase"),
       "path to filebase (collaborative server) binary")
       (kRSessionCollabServer,
        value<std::string>(&overlayOptions_[kRSessionCollabServer])
                                         ->default_value("0"),
       "whether the collaboration server should be owned by a session or by the server itself")
       (kRSessionExecCommand,
        value<std::string>(&overlayOptions_[kRSessionExecCommand])
                                         ->default_value(""),
        "wrapper command used to execute rsession binary")
       (kRSessionNoProfile,
        value<std::string>(&overlayOptions_[kRSessionNoProfile])
                                         ->default_value(""),
        "disable user profiles from executing on session start")
       (kRSessionDiagnosticsEnabled,
        value<std::string>(&overlayOptions_[kRSessionDiagnosticsEnabled])
                                         ->default_value(""),
        "enables or disables collection of rsession diagnostic data")
       (kRSessionDiagnosticsDir,
        value<std::string>(&overlayOptions_[kRSessionDiagnosticsDir])
                                         ->default_value("/tmp"),
        "directory where rsession diagnostics files will be stored")
       (kRSessionDiagnosticsStraceEnabled,
        value<std::string>(&overlayOptions_[kRSessionDiagnosticsStraceEnabled])
                                         ->default_value(""),
        "enables or disables collection of rsession strace data")
       (kRSessionDiagnosticsLibSegFault,
        value<std::string>(&overlayOptions_[kRSessionDiagnosticsLibSegFault])
                                         ->default_value(""),
        "path to libSegFault.so library for dumping stack trace information");

   pAuth->add_options()
       (kAuthStaySignedIn,
        value<std::string>(&overlayOptions_[kAuthStaySignedIn])
                             ->default_value("1"),
        "allow users to stay signed in across browser sessions")
       (kAuthGoogleAccounts,
        value<std::string>(&overlayOptions_[kAuthGoogleAccounts])
                             ->default_value("0"),
        "authenticate users with Google accounts")
        (kAuthGoogleAccountsForceLogin,
         value<std::string>(&overlayOptions_[kAuthGoogleAccountsForceLogin])
                             ->default_value("0"),
         "force login when authenticating with Google accounts")
        (kAuthGoogleAccountsRedirectBaseUri,
         value<std::string>(&overlayOptions_[kAuthGoogleAccountsRedirectBaseUri])
                             ->default_value(""),
         "override the detected redirect URI for Google accounts (needed if running behind a proxy without the X-RStudio-Request header)")
        (kAuthOpenId,
         value<std::string>(&overlayOptions_[kAuthOpenId])
                             ->default_value("0"),
         "authenticate using SAML SSO")
        (kAuthOpenIdBinPath,
         value<std::string>(&overlayOptions_[kAuthOpenIdBinPath])
                                      ->default_value("bin/rserver-openid"),
        "path to OpenID binary")
        (kAuthOpenIdIssuer,
         value<std::string>(&overlayOptions_[kAuthOpenIdIssuer])
                                      ->default_value(""),
        "HTTPS URL of the OpenID issuer and the location of '/.well-known/open-configuration'")
        (kAuthOpenIdBaseUri,
         value<std::string>(&overlayOptions_[kAuthOpenIdBaseUri])
                                      ->default_value(""),
        "override the detected base URI for the server (needed if running behind a proxy without the X-RStudio-Request header)")
        (kAuthOpenIdClientId,
         value<std::string>(&overlayOptions_[kAuthOpenIdClientId])
                                      ->default_value(""),
        "the client id credentials for OpenID")
        (kAuthOpenIdClientSecret,
         value<std::string>(&overlayOptions_[kAuthOpenIdClientSecret])
                                      ->default_value(""),
        "the client secret credentials for OpenID")
        (kAuthOpenIdScopes,
         value<std::string>(&overlayOptions_[kAuthOpenIdScopes])
                                      ->default_value(""),
        "any additional space-separated scopes required by the OpenID OP to return a username claim")
        (kAuthOpenIdUsernameClaim,
         value<std::string>(&overlayOptions_[kAuthOpenIdUsernameClaim])
                                      ->default_value("preferred_username"),
        "the name of the OpenID claim used to define the username")
        (kAuthSaml,
         value<std::string>(&overlayOptions_[kAuthSaml])
                             ->default_value("0"),
         "authenticate using SAML SSO")
        (kAuthSamlBinPath,
         value<std::string>(&overlayOptions_[kAuthSamlBinPath])
                                      ->default_value("bin/rserver-saml"),
        "path to SAML binary")
        (kAuthSamlMetadataPath,
         value<std::string>(&overlayOptions_[kAuthSamlMetadataPath])
                                      ->default_value(""),
        "path to the XML SAML metadata file (overrides the metada URL option if present)")
        (kAuthSamlMetadataUrl,
         value<std::string>(&overlayOptions_[kAuthSamlMetadataUrl])
                                      ->default_value(""),
        "location of the XML SAML metadata on the Identity Provider (requires backend connectivity)")
        (kAuthSamlIdpEntityId,
         value<std::string>(&overlayOptions_[kAuthSamlIdpEntityId])
                                      ->default_value(""),
        "the entity identifier (name or URI) of the Identity Provider (only used if no metadata defined)")
        (kAuthSamlIdpSsoUrl,
         value<std::string>(&overlayOptions_[kAuthSamlIdpSsoUrl])
                                      ->default_value(""),
        "endpoint able to receive SSO requests on the Identity Provider (only used if no metadata defined)")
        (kAuthSamlIdpSignCertPath,
         value<std::string>(&overlayOptions_[kAuthSamlIdpSignCertPath])
                                      ->default_value(""),
        "path to the PEM certificate file for verifying SAML signatures (only used if no metadata defined)")
        (kAuthSamlIdpPostBinding,
         value<std::string>(&overlayOptions_[kAuthSamlIdpPostBinding])
                                      ->default_value("0"),
        "when enabled uses HTTP `POST` for SSO, HTTP redirect otherwise (must match metadata if defined)")
        (kAuthSamlSsoInitiation,
         value<std::string>(&overlayOptions_[kAuthSamlSsoInitiation])
                                      ->default_value(""),
        "indicates if only \"idp\" or \"sp\" can initiate a SAML SSO sequence, if not defined both can initiate")
        (kAuthSamlSpBaseUri,
         value<std::string>(&overlayOptions_[kAuthSamlSpBaseUri])
                                      ->default_value(""),
        "override the detected base URI for the server (needed if running behind a proxy without the X-RStudio-Request header)")
        (kAuthSamlSpEncryptionKeyPath,
         value<std::string>(&overlayOptions_[kAuthSamlSpEncryptionKeyPath])
                                      ->default_value(""),
        "path to the PEM file containing the private key for decrypting SAML messages")
        (kAuthSamlSpEncryptionCertPath,
         value<std::string>(&overlayOptions_[kAuthSamlSpEncryptionCertPath])
                                      ->default_value(""),
        "path to the PEM certificate file for encrypted SAML messages")
        (kAuthSamlSpNameIdFormat,
         value<std::string>(&overlayOptions_[kAuthSamlSpNameIdFormat])
                                      ->default_value(""),
        "requests that the NameID Format be one of \"unspecified\", \"emailAddress\", \"persistent\" or \"transient\" (must match metadata if defined)")
        (kAuthSamlSpAttributeUsername,
         value<std::string>(&overlayOptions_[kAuthSamlSpAttributeUsername])
                                      ->default_value("Username"),
        "the name of the attribute in the SAML assertion used to define the username")
        (kAuthProxy,
         value<std::string>(&overlayOptions_[kAuthProxy])
                             ->default_value("0"),
        "authenticate using a special header set by a proxy")
        (kAuthProxySignInUrl,
         value<std::string>(&overlayOptions_[kAuthProxySignInUrl])
                             ->default_value(""),
        "url to sign in page for proxy authentication scheme")
        (kAuthProxySignInDelay,
         value<std::string>(&overlayOptions_[kAuthProxySignInDelay])
                             ->default_value("0"),
        "delay in seconds to show user's sign-in info when redirecting from the proxy sign in page")
        (kAuthProxyUserHeader,
          value<std::string>(&overlayOptions_[kAuthProxyUserHeader])
                              ->default_value("X-RStudio-Username"),
         "name of http header to read proxied identity from")
         (kAuthProxyUserHeaderRewrite,
           value<std::string>(&overlayOptions_[kAuthProxyUserHeaderRewrite])
                               ->default_value(""),
          "re-write rule for auth-proxy-user-header")
         (kAuthProxyRequireHmac,
           value<std::string>(&overlayOptions_[kAuthProxyRequireHmac])
                               ->default_value("0"),
          "require hmac signatures from proxy to authenticate")
       (kAuthPamSessionsEnabled,
        value<std::string>(&overlayOptions_[kAuthPamSessionsEnabled])
                             ->default_value("1"),
        "call the PAM session api")
       (kAuthPamSessionsProfile,
        value<std::string>(&overlayOptions_[kAuthPamSessionsProfile])
                             ->default_value("su"),
        "profile to use for PAM sessions")
       (kAuthPamSessionsUsePassword,
          value<std::string>(&overlayOptions_[kAuthPamSessionsUsePassword])
                               ->default_value("0"),
          "use password when creating PAM sessions")
       (kAuthPamSessionsClose,
          value<std::string>(&overlayOptions_[kAuthPamSessionsClose])
                               ->default_value("0"),
          "close PAM session when R session exits")
       (kLauncherPath,
        value<std::string>(&overlayOptions_[kLauncherPath])
                                      ->default_value("bin/rserver-launcher"),
        "path to launcher binary");

   pWWW->add_options()
        (kSslEnabled,
         value<std::string>(&overlayOptions_[kSslEnabled])->default_value("0"),
         "enable ssl")
         (kSslCertificate,
          value<std::string>(&overlayOptions_[kSslCertificate])
                             ->default_value(""),
          "path to ssl certificate")
         (kSslCertificateKey,
          value<std::string>(&overlayOptions_[kSslCertificateKey])
                             ->default_value(""),
          "path to ssl certificate key")
         (kSslProtocols,
          value<std::string>(&overlayOptions_[kSslProtocols])
                             ->default_value("TLSv1 TLSv1.1 TLSv1.2"),
          "supported ssl protocols")
         (kSslRedirectHttp,
          value<std::string>(&overlayOptions_[kSslRedirectHttp])
                             ->default_value("1"),
          "redirect http requests to https")
         (kSslHsts,
          value<std::string>(&overlayOptions_[kSslHsts])
                             ->default_value("1"),
          "enable strict transport security when SSL is in use")
         (kSslHstsMaxAge,
          value<std::string>(&overlayOptions_[kSslHstsMaxAge])
                             ->default_value("86400"),
          "maximum age for strict transport security")
         (kSslHstsIncludeSubdomains,
          value<std::string>(&overlayOptions_[kSslHstsIncludeSubdomains])
                             ->default_value("0"),
          "whether to include subdomains in HSTS protection")
         (kSpdyEnabled,
          value<std::string>(&overlayOptions_[kSpdyEnabled])->default_value("0"),
          "enable spdy")
         (kSpdyHeadersComp,
          value<std::string>(&overlayOptions_[kSpdyHeadersComp])
                                              ->default_value("0"),
          "spdy header compression level (0-9)")

         (kSpdyChunkSizeKb,
          value<std::string>(&overlayOptions_[kSpdyChunkSizeKb])
                                                    ->default_value("8"),
          "spdy max size (in kb) of chunks into which the response body is sliced.")
   ;

   pMonitor->add_options()
         (kMonitorPath,
          value<std::string>(&overlayOptions_[kMonitorPath])
                                         ->default_value("bin/rserver-monitor"),
          "path to monitor binary")
         (kMonitorStderrEnabled,
          value<std::string>(&overlayOptions_[kMonitorStderrEnabled])
                                                      ->default_value("0"),
          "enable logging of metrics to stderr")
         (kMonitorRrdEnabled,
          value<std::string>(&overlayOptions_[kMonitorRrdEnabled])
                                                      ->default_value("1"),
          "enable logging of metrics to rrd")
         (kMonitorDataPath,
          value<std::string>(&overlayOptions_[kMonitorDataPath])
                            ->default_value(kMonitorDefaultDataPath),
         "path to write log and rrd database files to")
         (kMonitorRStudioSessionMetrics,
          value<std::string>(&overlayOptions_[kMonitorRStudioSessionMetrics])
                            ->default_value("1"),
          "whether or not to collect metrics about session utilization per user")
         (kMonitorRrdRrdtoolBinary,
          value<std::string>(&overlayOptions_[kMonitorRrdRrdtoolBinary])
                                ->default_value(kMonitorDefaultRrdBinaryPath),
          "path to rrdtool binary")
         (kMonitorGraphiteEnabled,
          value<std::string>(&overlayOptions_[kMonitorGraphiteEnabled])
                                                   ->default_value("0"),
          "enable logging of metrics to graphite")
         (kMonitorGraphiteHost,
          value<std::string>(&overlayOptions_[kMonitorGraphiteHost])
                                                   ->default_value("127.0.0.1"),
          "host to send graphite metrics to")
         (kMonitorGraphitePort,
          value<std::string>(&overlayOptions_[kMonitorGraphitePort])
               ->default_value(
                   safe_convert::numberToString(kMonitorDefaultGraphitePort)),
          "port to send graphite metrics to")
         (kMonitorGraphiteClientId,
          value<std::string>(&overlayOptions_[kMonitorGraphiteClientId])
               ->default_value(""),
          "optional client id to include along with graphite metrics")
         (kAuditDataPath,
          value<std::string>(&overlayOptions_[kAuditDataPath])
                                      ->default_value(kAuditDefaultDataPath),
          "path to write audit data to")
         (kAuditRConsole,
          value<std::string>(&overlayOptions_[kAuditRConsole])
                                  ->default_value(kAuditRConsoleNone),
          "audit r console activity (none, input, or all)")
         (kAuditRConsoleUserLimitMonths,
          value<std::string>(&overlayOptions_[kAuditRConsoleUserLimitMonths])
            ->default_value(
               safe_convert::numberToString(kAuditRConsoleUserLimitMonthsDefault)),
          "number of months of user console data to retain in the audit directory")
         (kAuditRConsoleUserLimitMb,
          value<std::string>(&overlayOptions_[kAuditRConsoleUserLimitMb])
            ->default_value(
               safe_convert::numberToString(kAuditRConsoleUserLimitMbDefault)),
          "mb limit on user console actions to retain in the audit log")
         (kAuditRConsoleCompress,
          value<std::string>(&overlayOptions_[kAuditRConsoleCompress])
                                                         ->default_value("0"),
          "compress console audit log using gzip (gz) compression")
         (kAuditRConsoleFormat,
          value<std::string>(&overlayOptions_[kAuditRConsoleFormat])
                                      ->default_value(kAuditFormatCsv),
          "format for console audit log (csv or json)")

         (kAuditRSessions,
          value<std::string>(&overlayOptions_[kAuditRSessions])
                                  ->default_value(kDefaultOptionValue),
          "audit r session activity")
         (kAuditRSessionsLimitMonths,
          value<std::string>(&overlayOptions_[kAuditRSessionsLimitMonths])
            ->default_value(
               safe_convert::numberToString(kAuditRSessionsLimitMonthsDefault)),
          "number of months of session action data to retain in the audit directory")
         (kAuditRSessionsLimitMb,
          value<std::string>(&overlayOptions_[kAuditRSessionsLimitMb])
            ->default_value(
               safe_convert::numberToString(kAuditRSessionsLimitMbDefault)),
          "mb limit on session actions to retain in the audit log")
         (kAuditRSessionsFormat,
          value<std::string>(&overlayOptions_[kAuditRSessionsFormat])
                                      ->default_value(kAuditFormatCsv),
          "format for session audit log (csv or json)")

         (kSharedStoragePath,
          value<std::string>(&overlayOptions_[kSharedStoragePath])
                             ->default_value(""),
          "path to shared storage directory");
}

bool Options::validateOverlayOptions(std::string* pErrMsg,
                                     std::ostream& osWarnings)
{
   resolveOptionsDefaults(overlayOptions_);

   bool sslEnabled = getServerBoolOption(kSslEnabled);

   if (sslEnabled)
   {
      if (!validateSslPathOption(kSslCertificate, pErrMsg))
         return false;

      if (!validateSslPathOption(kSslCertificateKey, pErrMsg))
         return false;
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

   // do not allow password forwarding if we are not using pam authentication
   // in this case, we have no passwords to forward, which makes this combination meaningless
   bool pamAuth = !getServerBoolOption(kAuthProxy) &&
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
   FilePath secureUserHeaderPath = core::system::xdg::systemConfigFile("secure-proxy-user-header");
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

      // warn about PAM if password forwarding was not specified
      // this is generally required since launcher jobs do not run as root, and thus do not have permission
      // to use the pam_rootok model to login as other users
      if (getServerBoolOption(kAuthPamSessionsEnabled) &&
          !getServerBoolOption(kAuthPamSessionsUsePassword))
      {
         osWarnings <<
           "The " << std::string(kAuthPamSessionsEnabled) << " option"
           " generally cannot be used without the " << std::string(kAuthPamSessionsUsePassword) <<
           " option if using Launcher sessions, as they run as unprivileged (non-root) users"
           " and can not use pam_rootok. If you are unsure about this, you should likely enable " <<
           std::string(kAuthPamSessionsUsePassword) << std::endl;
      }

      // disable PAM logins if SSL is not used with the launcher while password forwarding is in place
      // without SSL it is not safe to forward the password into the Launcher session
      // as it could be sniffed over the network
      if (getServerBoolOption(kAuthPamSessionsEnabled) &&
          getServerBoolOption(kAuthPamSessionsUsePassword) &&
          !getServerBoolOption(kLauncherUseSsl))
      {
         osWarnings <<
           "The " << std::string(kAuthPamSessionsEnabled) << " option"
           " cannot be used without the " << std::string(kLauncherUseSsl) <<
           " option in order to protect user passwords when forwarding them while using Launcher sessions. Disabling PAM sessions." << std::endl;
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

   // forcefully disable project sharing
   // launcher validation above may have enabled multi session
   if (!getServerBoolOption(kServerMultiSession) && getServerBoolOption(kServerProjectSharing))
   {
      LOG_WARNING_MESSAGE("Multi session support is required for project sharing "
                           "so it has automatically been disabled.");
      overlayOptions_[kServerProjectSharing] = "0";
   }

   return true;
}

void Options::resolveOverlayOptions()
{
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

   // Unless enabled, the collab process runs on the server as opposed to a session even for non-launcher
   if (!getServerBoolOption(kLauncherSessionsEnabled) && !getServerBoolOption(kRSessionCollabServer))
   {
      pArgs->push_back(std::make_pair("--" kSessionCollabServer, "1"));
   }

   // export important path variables
   pEnvironment->push_back(
            std::make_pair(kServerTmpDirEnvVar, serverTmpDir().getAbsolutePath()));
   pEnvironment->push_back(
            std::make_pair(kServerLocalSocketPathEnvVar, serverLocalSocketPath().getAbsolutePath()));
   pEnvironment->push_back(
            std::make_pair(kMonitorSocketPathEnvVar, monitorSocketPath().getAbsolutePath()));
   pEnvironment->push_back(
            std::make_pair(kServerRpcSocketPathEnvVar, serverRpcSocketPath().getAbsolutePath()));
}

std::string Options::rsessionExecutable() const
{
   return "rsession-run";
}

} // namespace server
} // namespace rstudio
