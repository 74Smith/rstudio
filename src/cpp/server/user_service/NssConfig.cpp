/*
 * NssConfig.cpp
 *
 * Copyright (C) 2023 by Posit Software, PBC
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

#include "NssConfig.hpp"

#include <tuple>

#include <boost/algorithm/string/trim.hpp>

#include <core/FileSerializer.hpp>
#include <core/http/URL.hpp>

#include <shared_core/FilePath.hpp>

#include <server/ServerOptionsOverlay.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace user_service {
namespace nss {

namespace
{
static constexpr const char* kNssConfOptionServerAddress = "server-address";
static constexpr const char* kNssConfigOptionAdminTokenPath =
    "admin-token-path";
static constexpr const char* kNssConfigOptionUserTokenPath = "user-token-path";
static constexpr const char* kNssConfigOptionVerifyCerts = "verify-ssl-certs";

typedef std::tuple<NssConfig, Error> ConfigResult;

ConfigResult parseConfig(const std::string& config)
{
   NssConfig nssConfig;
   nssConfig.verifyCerts = true;

   std::istringstream iss(config);
   std::string line;
   while (std::getline(iss, line))
   {
      boost::algorithm::trim(line);
      if (line.empty() || line[0] == '#')
         continue;

      std::string::size_type pos = line.find("=");
      if (pos == std::string::npos || line.size() == 1)
         return std::make_tuple(
             nssConfig,
             systemError(boost::system::errc::not_supported,
                         "Invalid configuration line: " + line,
                         ERROR_LOCATION));

      std::string key = line.substr(0, pos);
      boost::algorithm::trim(key);
      std::string value = line.substr(pos + 1);
      boost::algorithm::trim(value);

      if (value.empty())
         return std::make_tuple(
             nssConfig,
             systemError(boost::system::errc::not_supported,
                         "Invalid configuration value for option: " + line,
                         ERROR_LOCATION));

      if (key == kNssConfOptionServerAddress)
      {
         nssConfig.serverAddress = value;
      }
      else if (key == kNssConfigOptionAdminTokenPath)
      {
         nssConfig.adminTokenPath = value;
      }
      else if (key == kNssConfigOptionUserTokenPath)
      {
         nssConfig.userTokenPath = value;
      }
      else if (key == kNssConfigOptionVerifyCerts)
      {
         nssConfig.verifyCerts = value == "1";
      }
      else
      {
         return std::make_tuple(
             nssConfig,
             systemError(boost::system::errc::not_supported,
                         "Invalid configuration option: " + key,
                         ERROR_LOCATION));
      }
   }

   return std::make_tuple(nssConfig, Success());
}

Error validateNssConfigResult(const ConfigResult nssConfigResult)
{
   Error error;
   NssConfig nssConfig;
   std::tie(nssConfig, error) = nssConfigResult;

   if (error)
      return error;

   // validate URL, which could be a unix socket path
   http::URL url(nssConfig.serverAddress);
   if (!url.isValid())
   {
      // If the URL is not valid, it could be a unix socket path
      // split into unix: and the path
      if (nssConfig.serverAddress.find("unix:") == 0)
      {
         // Check that the path exists
         FilePath socketPath(nssConfig.serverAddress.substr(5));
         if (!socketPath.exists())
         {
            return systemError(
                boost::system::errc::not_supported,
                "Invalid server address: " + nssConfig.serverAddress +
                    " (socket path does not exist)",
                ERROR_LOCATION);
         }
      }
      else
      {
         return systemError(boost::system::errc::not_supported,
                            "Invalid server address: " +
                                nssConfig.serverAddress + " (invalid URL)",
                            ERROR_LOCATION);
      }
   }

   return Success();
}

} // namespace

Error validateNsswitchConfig(const std::string& config)
{

   // config is the contents of /etc/nsswitch.conf file
   // we need to check that the passwd, shadow, and group entries contain "pwb"
   // entry

   // for example:
   // passwd:     files pwb
   // shadow:     files pwb
   // group:      files pwb

   bool hasPwbPasswd = false;
   bool hasPwbShadow = false;
   bool hasPwbGroup = false;

   std::istringstream iss(config);
   std::string line;

   while (std::getline(iss, line))
   {
      boost::algorithm::trim(line);
      if (line.empty() || line[0] == '#')
         continue;

      if (line.find("passwd") != std::string::npos)
      {
         if (line.find("pwb") != std::string::npos)
            hasPwbPasswd = true;
      }
      else if (line.find("shadow") != std::string::npos)
      {
         if (line.find("pwb") != std::string::npos)
            hasPwbShadow = true;
      }
      else if (line.find("group") != std::string::npos)
      {
         if (line.find("pwb") != std::string::npos)
            hasPwbGroup = true;
      }
   }

   std::string errorString = "Invalid /etc/nsswitch.conf file:";
   if (!hasPwbPasswd)
      errorString += " The passwd database must contain a \"pwb\" entry.";

   if (!hasPwbShadow)
      errorString += " The shadow database must contain a \"pwb\" entry.";

   if (!hasPwbGroup)
      errorString += " The group database must contain a \"pwb\" entry.";

   return hasPwbPasswd && hasPwbShadow && hasPwbGroup
              ? Success()
              : systemError(boost::system::errc::not_supported,
                            errorString,
                            ERROR_LOCATION);
}

Error validateWorkbenchConfig(const std::string& config)
{
   const ConfigResult nssConfigResult = parseConfig(config);
   return validateNssConfigResult(nssConfigResult);
}

Error validateWorkbenchConfig(const std::string& config, NssConfig* pNssConfig)
{
   const ConfigResult nssConfigResult = parseConfig(config);
   Error error = validateNssConfigResult(nssConfigResult);

   if (error)
      return error;
   
   NssConfig nssConfig;
   std::tie(nssConfig, error) = nssConfigResult;

   pNssConfig->serverAddress = nssConfig.serverAddress;
   pNssConfig->verifyCerts = nssConfig.verifyCerts;

   pNssConfig->adminTokenPath = nssConfig.adminTokenPath.empty()
                                    ? kNssDefaultAdminTokenPath
                                    : nssConfig.adminTokenPath;

   pNssConfig->userTokenPath = nssConfig.userTokenPath.empty()
                                   ? kNssDefaultUserTokenPath
                                   : nssConfig.userTokenPath;

   return Success();
}

NssConfig defaultConfig()
{
   std::string addr = getServerStringOption(kLauncherSessionsCallbackAddress);
   const bool useSsl = getServerBoolOption(kSslEnabled);
   const std::string scheme = useSsl ? "https://" : "http://";
   if (addr.rfind("http", 0) != 0)
   {
      // Add a scheme prefix to bare hostnames and IP addresses.
      addr = scheme + addr;
   }
   if (!getServerBoolOption(kLauncherSessionsEnabled) || addr.empty())
   {
      addr = scheme + "localhost:" + getServerStringOption("www-port");
   }

   NssConfig config;
   config.serverAddress = addr;
   config.adminTokenPath = kNssDefaultAdminTokenPath;
   config.userTokenPath = kNssDefaultUserTokenPath;
   config.verifyCerts = true;
   return config;
}

Error writeConfig(const FilePath& path, const NssConfig& config)
{
   std::ostringstream s;
   s << kNssConfOptionServerAddress << "=" << config.serverAddress << "\n"
     << kNssConfigOptionAdminTokenPath << "=" << config.adminTokenPath << "\n"
     << kNssConfigOptionUserTokenPath << "=" << config.userTokenPath << "\n"
     << kNssConfigOptionVerifyCerts << "=" << (config.verifyCerts ? "1" : "0")
     << "\n";

   return writeStringToFile(path, s.str());
}

Error writeDefaultConfig(const FilePath& path, NssConfig* pConfig)
{
   *pConfig = defaultConfig();
   return writeConfig(path, *pConfig);
}

} // namespace nss
} // namespace user_service
} // namespace server
} // namespace rstudio
