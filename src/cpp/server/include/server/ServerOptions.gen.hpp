/*
 * ServerOptions.gen.hpp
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

#ifndef SERVER_SERVER_OPTIONS_GEN_HPP
#define SERVER_SERVER_OPTIONS_GEN_HPP

#include <string>
#include <map>

#include <boost/regex.hpp>
#include <boost/utility.hpp>

#include <shared_core/FilePath.hpp>
#include <shared_core/SafeConvert.hpp>

#include <core/ProgramOptions.hpp>

#include <core/system/PosixUser.hpp>
#include <core/system/PosixSystem.hpp>
#include <core/system/Xdg.hpp>
#include <core/system/Types.hpp>

#include <monitor/MonitorConstants.hpp>

namespace rstudio {
namespace core {
   class ProgramStatus;
}
}

namespace std
{
   // needed for boost to compile std::vector<std::string> default value for option
   inline std::ostream& operator<<(std::ostream &os, const std::vector<std::string>& vec)
   {
      for (auto item : vec)
      {
         os << item << " ";
      }

      return os;
   }
}

namespace rstudio {
namespace server {

class GeneratedOptions
{
public:
   virtual ~GeneratedOptions() {}

   virtual core::ProgramStatus read(int argc,
                                    char * const argv[],
                                    std::ostream& osWarnings) = 0;

   bool verifyInstallation() const
   {
      return verifyInstallation_;
   }

   std::string serverWorkingDir() const
   {
      return std::string(serverWorkingDir_.c_str());
   }

   bool serverOffline() const
   {
      return serverOffline_;
   }

   std::string serverUser() const
   {
      return std::string(serverUser_.c_str());
   }

   bool serverDaemonize() const { return serverDaemonize_; }

   std::string serverPidFile() const { return serverPidFile_; }

   bool serverSetUmask() const { return serverSetUmask_; }

   core::FilePath serverDataDir() const
   {
      return core::FilePath(serverDataDir_);
   }

   const std::vector<std::string>& serverAddHeaders() const
   {
      return serverAddHeaders_;
   }

   // www
   std::string wwwAddress() const
   {
      return std::string(wwwAddress_.c_str()) ;
   }

   std::string wwwPort(bool secure = false) const
   {
      if (!wwwPort_.empty())
      {
         return std::string(wwwPort_.c_str());
      }
      else
      {
         if (secure)
            return std::string("443");
         else
            return std::string("8787");
      }
   }

   std::string wwwUrlPathPrefix() const
   {
      return std::string(wwwUrlPathPrefix_.c_str());
   }

   std::string wwwLocalPath() const
   {
      return std::string(wwwLocalPath_.c_str());
   }

   std::string wwwFrameOrigin() const
   {
      return std::string(wwwFrameOrigin_.c_str());
   }

   core::FilePath wwwSymbolMapsPath() const
   {
      return core::FilePath(wwwSymbolMapsPath_.c_str());
   }

   bool wwwUseEmulatedStack() const
   {
      return wwwUseEmulatedStack_;
   }

   int wwwThreadPoolSize() const
   {
      return wwwThreadPoolSize_;
   }

   bool wwwProxyLocalhost() const
   {
      return wwwProxyLocalhost_;
   }

   bool wwwVerifyUserAgent() const
   {
      return wwwVerifyUserAgent_;
   }

   bool wwwEnableOriginCheck() const
   {
      return wwwEnableOriginCheck_;
   }

   std::vector<boost::regex> wwwAllowedOrigins()
   {
      return wwwAllowedOrigins_;
   }

   bool wwwIFrameEmbedding() const
   {
      return wwwIFrameEmbedding_;
   }

   bool wwwLegacyCookies() const
   {
      return wwwLegacyCookies_;
   }

   bool wwwIFrameLegacyCookies() const
   {
      return wwwIFrameEmbedding_ && wwwLegacyCookies_;
   }

   // auth
   bool authNone()
   {
      return authNone_;
   }

   bool authValidateUsers()
   {
      return authValidateUsers_;
   }

   int authStaySignedInDays()
   {
      return authStaySignedInDays_;
   }

   int authTimeoutMinutes()
   {
      return authTimeoutMinutes_;
   }

   bool authEncryptPassword()
   {
      return authEncryptPassword_;
   }

   std::string authLoginPageHtml()
   {
      return authLoginPageHtml_;
   }

   std::string authRdpLoginPageHtml()
   {
      return authRdpLoginPageHtml_;
   }

   std::string authRequiredUserGroup()
   {
      return std::string(authRequiredUserGroup_.c_str());
   }

   unsigned int authMinimumUserId()
   {
      return authMinimumUserId_;
   }

   int authSignInThrottleSeconds()
   {
      return authSignInThrottleSeconds_;
   }

   std::string authPamHelperPath() const
   {
      return std::string(authPamHelperPath_.c_str());
   }

   core::FilePath authRevocationListDir() const
   {
      return core::FilePath(authRevocationListDir_);
   }

   bool authPamRequirePasswordPrompt() const
   {
      return authPamRequirePasswordPrompt_;
   }

   bool authCookiesForceSecure() const
   {
      return authCookiesForceSecure_;
   }

   // rsession
   std::string rsessionWhichR() const
   {
      return std::string(rsessionWhichR_.c_str());
   }

   std::string rsessionPath() const
   {
      return std::string(rsessionPath_.c_str());
   }

   std::string rldpathPath() const
   {
      return std::string(rldpathPath_.c_str());
   }

   std::string rsessionLdLibraryPath() const
   {
      return std::string(rsessionLdLibraryPath_.c_str());
   }

   std::string rsessionConfigFile() const
   {
      return std::string(rsessionConfigFile_.c_str());
   }

   int rsessionProxyMaxWaitSeconds()
   {
      return rsessionProxyMaxWaitSeconds_;
   }

   std::string monitorSharedSecret() const
   {
      return std::string(monitorSharedSecret_.c_str());
   }

   int monitorIntervalSeconds() const
   {
      return monitorIntervalSeconds_;
   }

   core::FilePath secureCookieKeyFile() const
   {
      return core::FilePath(secureCookieKeyFile_);
   }

   std::string getOverlayOption(const std::string& name)
   {
      return overlayOptions_[name];
   }

   // database
   std::string databaseConfigFile() const
   {
      return databaseConfigFile_;
   }

protected:
   rstudio::core::program_options::OptionsDescription
   buildOptions(boost::program_options::options_description* pVerify,
                boost::program_options::options_description* pServer,
                boost::program_options::options_description* pWWW,
                boost::program_options::options_description* pRSession,
                boost::program_options::options_description* pDatabase,
                boost::program_options::options_description* pAuth,
                boost::program_options::options_description* pMonitor,
                std::vector<std::string>* pWwwAllowedOrigins,
                std::string* pAuthLoginPageHtml,
                std::string* pAuthRdpLoginPageHtml,
                std::string* pAuthMinimumUserId)
   {
      using namespace rstudio::core;
      using namespace boost::program_options;

      pVerify->add_options()
         ("verify-installation",
         value<bool>(&verifyInstallation_)->default_value(false),
         "verify the current installation");

      pServer->add_options()
         ("server-working-dir",
            value<std::string>(&serverWorkingDir_)->default_value("/"),
            "program working directory")
         ("server-user",
            value<std::string>(&serverUser_)->default_value("rstudio-server"),
            "program user")
         ("server-daemonize",
            value<bool>(&serverDaemonize_)->default_value(
                                         core::system::effectiveUserIsRoot()),
            "run program as daemon")
         ("server-pid-file",
            value<std::string>(&serverPidFile_)->default_value("/var/run/rstudio-server.pid"),
            "location of pid file to write (only in daemon mode)")
         ("server-app-armor-enabled",
           value<bool>(&serverAppArmorEnabled_)->default_value(0),
           "is app armor enabled for this session")
         ("server-set-umask",
            value<bool>(&serverSetUmask_)->default_value(1),
            "set the umask to 022 on startup")
         ("secure-cookie-key-file",
           value<std::string>(&secureCookieKeyFile_)->default_value(""),
           "path override for secure cookie key")
         ("server-data-dir",
            value<std::string>(&serverDataDir_)->default_value("/var/run/rstudio-server"),
            "path to data directory where rstudio server will write run-time state")
         ("server-add-header",
          value<std::vector<std::string>>(&serverAddHeaders_)->default_value(std::vector<std::string>{})->multitoken(),
            "adds a header to all responses from RStudio Server");

      pWWW->add_options()
         ("www-address",
            value<std::string>(&wwwAddress_)->default_value("0.0.0.0"),
            "server address")
         ("www-port",
            value<std::string>(&wwwPort_)->default_value(""),
            "port to listen on")
         ("www-url-path-prefix",
            value<std::string>(&wwwUrlPathPrefix_)->default_value("/"),
            "the path prefix added by a proxy to the RStudio url")
         ("www-local-path",
            value<std::string>(&wwwLocalPath_)->default_value("www"),
            "www files path")
         ("www-symbol-maps-path",
            value<std::string>(&wwwSymbolMapsPath_)->default_value(
                                                         "www-symbolmaps"),
           "www symbol maps path")
         ("www-use-emulated-stack",
          value<bool>(&wwwUseEmulatedStack_)->default_value(false),
          "use gwt emulated stack")
         ("www-thread-pool-size",
            value<int>(&wwwThreadPoolSize_)->default_value(2),
            "thread pool size")
         ("www-proxy-localhost",
            value<bool>(&wwwProxyLocalhost_)->default_value(true),
            "proxy requests to localhost ports over main server port")
         ("www-verify-user-agent",
            value<bool>(&wwwVerifyUserAgent_)->default_value(true),
            "verify that the user agent is compatible")
         ("www-iframe-embedding",
            value<bool>(&wwwIFrameEmbedding_)->default_value(false),
            "indicate whether RStudio is embedded into an iFrame so cookies' SameSite behavior can be adjusted")
         ("www-legacy-cookies",
            value<bool>(&wwwLegacyCookies_)->default_value(false),
            "indicate whether RStudio should revert to legacy behavior and not set SameSite on or to emit a second legacy cookie when iFrame embedding is in use")
         ("www-frame-origin",
            value<std::string>(&wwwFrameOrigin_)->default_value("none"),
            "allowed origin for hosting frame")
         ("www-enable-origin-check",
            value<bool>(&wwwEnableOriginCheck_)->default_value(false),
            "enable check that ensures request origin is from the host domain")
         ("www-allow-origin",
            value<std::vector<std::string>>(pWwwAllowedOrigins)->default_value(std::vector<std::string>{})->multitoken(),
            "allows requests from this origin, even if it does not match the host domain");

      pRSession->add_options()
         ("rsession-which-r",
            value<std::string>(&rsessionWhichR_)->default_value(""),
            "path to main R program (e.g. /usr/bin/R)")
         ("rsession-path",
            value<std::string>(&rsessionPath_)->default_value("rsession"),
            "path to rsession executable")
         ("rldpath-path",
            value<std::string>(&rldpathPath_)->default_value("r-ldpath"),
            "path to r-ldpath script")
         ("rsession-ld-library-path",
            value<std::string>(&rsessionLdLibraryPath_)->default_value(""),
            "default LD_LIBRARY_PATH for rsession")
         ("rsession-config-file",
            value<std::string>(&rsessionConfigFile_)->default_value(""),
            "path to rsession config file")
         ("rsession-proxy-max-wait-secs",
           value<int>(&rsessionProxyMaxWaitSeconds_)->default_value(10),
            "max time to wait when proxying requests to rsession")
         ("rsession-memory-limit-mb",
            value<int>(&deprecatedMemoryLimitMb_)->default_value(0),
            "rsession memory limit (mb) - DEPRECATED")
         ("rsession-stack-limit-mb",
            value<int>(&deprecatedStackLimitMb_)->default_value(0),
            "rsession stack limit (mb) - DEPRECATED")
         ("rsession-process-limit",
            value<int>(&deprecatedUserProcessLimit_)->default_value(0),
            "rsession user process limit - DEPRECATED");

      pDatabase->add_options()
         ("database-config-file",
            value<std::string>(&databaseConfigFile_)->default_value(""),
            "path to database.conf configuration file");

      pAuth->add_options()
         ("auth-none",
           value<bool>(&authNone_)->default_value(
                                    !core::system::effectiveUserIsRoot()),
           "don't do any authentication")
         ("auth-validate-users",
           value<bool>(&authValidateUsers_)->default_value(
                                    core::system::effectiveUserIsRoot()),
           "validate that authenticated users exist on the target system")
         ("auth-stay-signed-in-days",
           value<int>(&authStaySignedInDays_)->default_value(30),
          "number of days for stay signed in option")
         ("auth-timeout-minutes",
           value<int>(&authTimeoutMinutes_)->default_value(60),
           "number of minutes users will stay logged in while idle before required to sign in again")
         ("auth-encrypt-password",
           value<bool>(&authEncryptPassword_)->default_value(true),
           "encrypt password sent from login form")
         ("auth-login-page-html",
           value<std::string>(pAuthLoginPageHtml)->default_value(
              core::system::xdg::systemConfigFile("login.html").getAbsolutePath()),
           "path to file containing additional html for login page")
         ("auth-rdp-login-page-html",
           value<std::string>(pAuthRdpLoginPageHtml)->default_value(
              core::system::xdg::systemConfigFile("rdplogin.html").getAbsolutePath()),
           "path to file containing additional html for RDP login page")
         ("auth-required-user-group",
           value<std::string>(&authRequiredUserGroup_)->default_value(""),
           "limit to users belonging to the specified group")
         ("auth-minimum-user-id",
           value<std::string>(pAuthMinimumUserId)->default_value("auto"),
           "limit to users with a required minimum user id")
         ("auth-pam-helper-path",
           value<std::string>(&authPamHelperPath_)->default_value("rserver-pam"),
          "path to PAM helper binary")
         ("auth-pam-require-password-prompt",
           value<bool>(&authPamRequirePasswordPrompt_)->default_value(true),
           "whether or not to require the Password: prompt before sending the password via PAM")
         ("auth-pam-requires-priv",
           value<bool>(&deprecatedAuthPamRequiresPriv_)->default_value(true),
           "deprecated: will always be true")
         ("auth-sign-in-throttle-seconds",
           value<int>(&authSignInThrottleSeconds_)->default_value(5),
           "minimum amount of time a user must wait before attempting to sign in again")
         ("auth-revocation-list-dir",
           value<std::string>(&authRevocationListDir_)->default_value(""),
           "path to the directory which contains the revocation list to be used for storing expired auth tokens")
         ("auth-cookies-force-secure",
           value<bool>(&authCookiesForceSecure_)->default_value(false),
           "forces auth cookies to be marked as secure - should be enabled if running an SSL terminator infront of RStudio Server");

      pMonitor->add_options()
         (kMonitorIntervalSeconds,
          value<int>(&monitorIntervalSeconds_)->default_value(60),
          "monitoring interval");

      // define program options
      FilePath defaultConfigPath = core::system::xdg::systemConfigFile("rserver.conf");
      std::string configFile = defaultConfigPath.exists() ?
                               defaultConfigPath.getAbsolutePath() : "";
      if (!configFile.empty())
         LOG_INFO_MESSAGE("Reading server configuration from " + configFile);

      return program_options::OptionsDescription("rserver", configFile);
   }

   core::FilePath installPath_;
   bool verifyInstallation_;
   std::string serverWorkingDir_;
   std::string serverUser_;
   bool serverDaemonize_;
   std::string serverPidFile_;
   bool serverAppArmorEnabled_;
   bool serverSetUmask_;
   bool serverOffline_;
   std::string serverDataDir_;
   std::vector<std::string> serverAddHeaders_;
   std::string wwwAddress_ ;
   std::string wwwPort_ ;
   std::string wwwUrlPathPrefix_ ;
   std::string wwwLocalPath_ ;
   std::string wwwSymbolMapsPath_;
   std::string wwwFrameOrigin_;
   bool wwwUseEmulatedStack_;
   int wwwThreadPoolSize_;
   bool wwwProxyLocalhost_;
   bool wwwVerifyUserAgent_;
   bool wwwEnableOriginCheck_;
   std::vector<boost::regex> wwwAllowedOrigins_;
   bool wwwIFrameEmbedding_;
   bool wwwLegacyCookies_;
   bool authNone_;
   bool authValidateUsers_;
   int authStaySignedInDays_;
   int authTimeoutMinutes_;
   bool authEncryptPassword_;
   std::string authLoginPageHtml_;
   std::string authRdpLoginPageHtml_;
   std::string authRequiredUserGroup_;
   unsigned int authMinimumUserId_;
   std::string authPamHelperPath_;
   bool authPamRequirePasswordPrompt_;
   int authSignInThrottleSeconds_;
   std::string authRevocationListDir_;
   bool authCookiesForceSecure_;
   std::string rsessionWhichR_;
   std::string rsessionPath_;
   std::string rldpathPath_;
   std::string rsessionConfigFile_;
   std::string rsessionLdLibraryPath_;
   int rsessionProxyMaxWaitSeconds_;
   std::string monitorSharedSecret_;
   int monitorIntervalSeconds_;
   std::string secureCookieKeyFile_;
   std::string databaseConfigFile_;
   int deprecatedUserProcessLimit_;
   int deprecatedStackLimitMb_;
   int deprecatedMemoryLimitMb_;
   bool deprecatedAuthPamRequiresPriv_;
   std::map<std::string,std::string> overlayOptions_;
};

} // namespace server
} // namespace rstudio

#endif
