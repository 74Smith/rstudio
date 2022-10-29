/*
 * DesktopSessionServersOverlay.cpp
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

#include "DesktopSessionServersOverlay.hpp"

#include <boost/make_shared.hpp>
#include <QApplication>
#include <QJsonArray>

#include <core/FileSerializer.hpp>
#include <core/Version.hpp>

#include <core/http/TcpIpBlockingClient.hpp>
#include <core/http/TcpIpBlockingClientSsl.hpp>
#include <core/http/URL.hpp>

#include <core/json/JsonRpc.hpp>

#include <core/system/Xdg.hpp>

#include "DesktopUtils.hpp"

#include "pro/DesktopOptionsPro.hpp"
#include "pro/DesktopSessionLaunchLocationDialogPro.hpp"
#include "pro/DesktopSessionServerSettingsDialogPro.hpp"

#include "desktop-config.h"

#define kSessionServersConf "session-servers.conf"

using namespace rstudio::core;

namespace rstudio {
namespace desktop {

namespace {

FilePath adminConfFile()
{
   return core::system::xdg::systemConfigDir().completeChildPath(kSessionServersConf);
}

FilePath userConfFile()
{
   return core::system::xdg::userConfigDir().completeChildPath(kSessionServersConf);
}

SessionLocation sessionLocationFromStr(const std::string& str)
{
   if (str == "Locally")
      return SessionLocation::Locally;
   else if (str == "Server")
      return SessionLocation::Server;
   else
      return SessionLocation::Ask;
}

std::string sessionLocationToStr(SessionLocation location)
{
   switch (location)
   {
      case SessionLocation::Locally:
         return "Locally";
      case SessionLocation::Server:
         return "Server";
      case SessionLocation::Ask:
      default:
         return "Ask";
   }
}

CloseServerSessions closeServerSessionsOnExitFromStr(const std::string& str)
{
   if (str == "Ask")
      return CloseServerSessions::Ask;
   else if (str == "Always")
      return CloseServerSessions::Always;
   else
      return CloseServerSessions::Never;
}

std::string closeServerSessionsOnExitToStr(CloseServerSessions close)
{
   switch (close)
   {
      case CloseServerSessions::Always:
         return "Always";
      case CloseServerSessions::Ask:
         return "Ask";
      case CloseServerSessions::Never:
      default:
         return "Never";
   }
}

} // anonymous namespace

DesktopSessionServers& sessionServers()
{
   static DesktopSessionServers singleton;
   return singleton;
}

DesktopSessionServers::DesktopSessionServers() = default;

void DesktopSessionServers::showSessionServerOptionsDialog(QWidget* parent)
{
   SessionServerSettingsDialog dialog(parent);
   dialog.exec();
}

LaunchLocationResult DesktopSessionServers::showSessionLaunchLocationDialog()
{
   SessionLaunchLocationDialog dialog;
   int ret = dialog.exec();

   LaunchLocationResult result;
   result.dialogResult = ret;
   result.sessionServer = dialog.getSessionServer();

   return result;
}

void DesktopSessionServers::setPendingSessionServerReconnect(const SessionServer& server)
{
   pendingSessionServerReconnect_ = server;
}

boost::optional<SessionServer> DesktopSessionServers::getPendingSessionServerReconnect()
{
   boost::optional<SessionServer> pendingReconnect = pendingSessionServerReconnect_;
   pendingSessionServerReconnect_ = boost::none;
   return pendingReconnect;
}

QJsonObject SessionServerPathMapping::toJson() const
{
   // ensure there are no trailing slashes on the path
   std::string path = localPath();
   boost::trim_right_if(path, boost::is_any_of("/\\"));

   QString qLocalPath = QString::fromStdString(path);

   return {
      { QStringLiteral("localPath"), createAliasedPath(qLocalPath) },
      { QStringLiteral("remotePath"), QString::fromStdString(remotePath()) }
   };
}

SessionServerPathMapping SessionServerPathMapping::fromJson(const QJsonObject& pathMappingJson)
{
   QJsonValue localPath = pathMappingJson[QStringLiteral("localPath")];
   QJsonValue remotePath = pathMappingJson[QStringLiteral("remotePath")];

   if (localPath.isString() && remotePath.isString())
   {
      return SessionServerPathMapping(localPath.toString().toStdString(),
                                      remotePath.toString().toStdString());
   }

   return SessionServerPathMapping();
}

const std::string& SessionServer::label() const
{
   if (!name().empty())
      return name();
   else
      return url();
}

QJsonObject SessionServer::toJson() const
{
   QJsonArray pathMappingsArray;
   for (const SessionServerPathMapping& mapping : pathMappings())
   {
      pathMappingsArray.push_back(mapping.toJson());
   }

   return {
      { QStringLiteral("name"), QString::fromStdString(label()) },
      { QStringLiteral("url"), QString::fromStdString(url()) },
      { QStringLiteral("allowPathMapping"), allowPathMapping() },
      { QStringLiteral("pathMappings"), pathMappingsArray }
   };
}

SessionServer SessionServer::fromJson(const QJsonObject& sessionServerJson)
{
   SessionServer server;

   QJsonValue name = sessionServerJson[QStringLiteral("name")];
   QJsonValue url = sessionServerJson[QStringLiteral("url")];
   QJsonValue allowMapping = sessionServerJson[QStringLiteral("allowPathMapping")];
   QJsonValue pathMappings = sessionServerJson[QStringLiteral("pathMappings")];

   if (name.isString())
      server.name_ = name.toString().toStdString();

   if (url.isString())
      server.url_ = url.toString().toStdString();

   if (server.name_ == server.url_)
      server.name_.clear();

   if (allowMapping.isBool())
      server.allowPathMapping_ = allowMapping.toBool();

   if (pathMappings.isArray())
   {
      for (const QJsonValue& val : pathMappings.toArray())
      {
         if (!val.isObject())
            continue;

         QJsonObject mapObj = val.toObject();

         SessionServerPathMapping mapping = SessionServerPathMapping::fromJson(mapObj);
         if (!mapping.empty())
            server.pathMappings_.push_back(mapping);
      }
   }

   return server;
}

bool SessionServer::cookieBelongs(const QNetworkCookie& cookie) const
{
   // the cookie belongs if it comes from the same domain
   // we do not check for the cookie's path because all RStudio cookies are acceptable
   // for all paths, i.e. /
   QString domain = cookie.domain();
   QUrl serverUrl = QString::fromStdString(url_);
   QString serverHost = serverUrl.host();

   if (domain == serverHost)
      return true;

   // note that domains sometimes start with a ".", indicating that all domain names that
   // end in what comes after the dot should match
   if (boost::starts_with(domain.toStdString(), "."))
   {
      std::string cookieDomain = domain.toStdString().substr(1);
      return boost::ends_with(serverHost.toStdString(), cookieDomain);
   }

   return false;
}

Error SessionServer::test()
{
   http::URL url(url_);
   if (!url.isValid())
   {
      return systemError(boost::system::errc::invalid_argument,
                         "URL " + url_ + " is invalid",
                         ERROR_LOCATION);
   }

   url = http::URL::complete(url.absoluteURL() + "/", "desktop/session_launch_info");
   if (!url.isValid())
   {
      return systemError(boost::system::errc::invalid_argument,
                         "URL " + url_ + "/desktop/session_launch_info is invalid",
                         ERROR_LOCATION);
   }

   http::Request request;
   request.setUri(url.path());
   request.setHost(url.host());
   request.setMethod("GET");

   Error error;
   http::Response response;

   if (url.protocol() == "http")
   {
      error = http::sendRequest(url.hostname(),
                                url.portStr(),
                                desktop::optionsPro().getSessionServerConnectionTimeoutSeconds(),
                                request,
                                &response);
   }
   else
   {
      error = http::sendSslRequest(url.hostname(),
                                   url.portStr(),
                                   desktop::optionsPro().verifySslCerts(),
                                   desktop::optionsPro().getSessionServerConnectionTimeoutSeconds(),
                                   request,
                                   &response);
   }

   if (error)
   {
      error.addOrUpdateProperty("description", "Could not connect to server " + url_);
      return error;
   }

   if (response.statusCode() == http::status::Ok)
   {
      json::JsonRpcResponse jsonResponse;
      if (!json::JsonRpcResponse::parse(response.body(), &jsonResponse))
      {
         Error responseError = systemError(boost::system::errc::protocol_error,
                                           "Server " + url_ + " returned invalid response: " + response.statusMessage(),
                                           ERROR_LOCATION);
         responseError.addProperty("responseBody", response.body());
         return responseError;
      }

      json::Value jsonResult = jsonResponse.result();
      if (!jsonResult.isObject())
      {
         Error responseError = systemError(boost::system::errc::protocol_error,
                                           "Server " + url_ + " returned invalid response: " + response.statusMessage(),
                                           ERROR_LOCATION);
         responseError.addProperty("responseBody", response.body());
         return responseError;
      }

      json::Object responseObject = jsonResult.getObject();

      std::string minSupportedVersion;
      error = json::readObject(responseObject,
                               "minDesktopVersionSupported", minSupportedVersion);
      if (error)
         return error;

      Version supportedVersion(minSupportedVersion);
      Version thisVersion(RSTUDIO_VERSION);

      if (thisVersion < supportedVersion)
      {
         return systemError(boost::system::errc::protocol_error,
                            "Desktop version too low for server " + url_ + ".\n\n" +
                               "Min supported version: " + static_cast<std::string>(supportedVersion) + "\n" +
                               "Desktop version: " + static_cast<std::string>(thisVersion),
                            ERROR_LOCATION);
      }

      return Success();
   }
   else if (response.statusCode() == http::status::NotFound)
   {
      return systemError(boost::system::errc::protocol_error,
                         "Endpoint " + url.path() + " not found for server: " + url_ + "\n\n" +
                            "Please ensure that the URL is correct, and ensure that your server is up-to-date.",
                         ERROR_LOCATION);
   }
   else
   {
      return systemError(boost::system::errc::protocol_error,
                         "Endpoint " + url.path() + " returned invalid HTTP status " + response.statusMessage() +
                            " for server: " + url_ + "\n\n" +
                            "Please ensure that the URL is correct.",
                         ERROR_LOCATION);
   }
}

SessionServerSettings& sessionServerSettings()
{
   static SessionServerSettings singleton;
   return singleton;
}

SessionServerSettings::SessionServerSettings() :
   sessionLocation_(SessionLocation::Ask),
   closeServerSessionsOnExit_(CloseServerSessions::Never)
{
   optionsFile_ = adminConfFile();

   if (!optionsFile_.exists())
   {
      optionsFile_ = userConfFile();

      if (!optionsFile_.exists())
      {
         // Check for old (pre 1.4) option path
         FilePath oldOptions = core::system::userSettingsPath(core::system::userHomePath(),
                 "R", true).completePath(kSessionServersConf);
         if (oldOptions.exists())
         {
            Error migrationError = oldOptions.move(optionsFile_);
            if (migrationError)
            {
                LOG_ERROR(migrationError);
                return;
            }
         }
         else
         {
            // no conf file, old or new - bail early
            return;
         }
      }
   }

   std::string jsonStr;
   Error error = core::readStringFromFile(optionsFile_, &jsonStr);
   if (error)
   {
      LOG_ERROR(error);
      LOG_ERROR_MESSAGE("Could not read session server settings from " +
                        optionsFile_.getAbsolutePath());
      return;
   }

   jsonStr = string_utils::utf8ToSystem(jsonStr);

   json::Value val;
   error = val.parse(jsonStr);
   if (error)
   {
      log::logError(error, ERROR_LOCATION);
      LOG_ERROR_MESSAGE("Invalid session server settings read from " +
                        optionsFile_.getAbsolutePath());
      return;
   }

   if (!val.isObject())
   {
      LOG_ERROR_MESSAGE("Invalid session server settings json object read from " +
                        optionsFile_.getAbsolutePath());
      return;
   }

   json::Object obj = val.getObject();

   json::Array serversArray;
   std::string sessionLocationStr, closeSessionsOnExitStr;
   error = json::readObject(obj,
                            "servers", serversArray,
                            "defaultSessionLocation", sessionLocationStr,
                            "closeServerSessionsOnExit", closeSessionsOnExitStr);

   if (error)
   {
      LOG_ERROR(error);
      LOG_ERROR_MESSAGE("Invalid session server settings json object read from " +
                        optionsFile_.getAbsolutePath());
      return;
   }

   for (const json::Value& serverVal : serversArray)
   {
      auto onError = [&](const Error& error)
      {
         if (error)
         {
            LOG_ERROR(error);
         }

         LOG_ERROR_MESSAGE("Skipping invalid session server " + serverVal.write());
      };

      if (!val.isObject())
      {
         onError(Success());
         continue;
      }

      json::Object serverObj = serverVal.getObject();

      std::string name, url;
      bool isDefault = false;
      error = json::readObject(serverObj,
                               "name", name,
                               "url", url,
                               "isDefault", isDefault);
      if (error)
      {
         onError(error);
         continue;
      }

      bool allowPathMapping = false;
      error = json::getOptionalParam(serverObj, "allowPathMapping", false, &allowPathMapping);
      if (error)
      {
         onError(error);
         continue;
      }

      json::Array pathMappingsArray;
      error = json::getOptionalParam(serverObj, "pathMappings", json::Array(), &pathMappingsArray);
      if (error)
      {
         onError(error);
         continue;
      }

      std::vector<SessionServerPathMapping> pathMappings;
      for (const json::Value& pathMappingVal : pathMappingsArray)
      {
         if (!pathMappingVal.isObject())
         {
            LOG_ERROR_MESSAGE("Invalid path mapping: " + pathMappingVal.write());
            continue;
         }

         json::Object pathMappingObj = pathMappingVal.getObject();

         std::string localPath, remotePath;
         error = json::readObject(pathMappingObj,
                                  "localPath", localPath,
                                  "remotePath", remotePath);
         if (error)
         {
            LOG_ERROR(error);
            LOG_ERROR_MESSAGE("Invalid path mapping object: " + pathMappingVal.write());
            continue;
         }

         pathMappings.emplace_back(localPath, remotePath);
      }

      servers_.emplace_back(name, url, isDefault, allowPathMapping, pathMappings);
   }

   sessionLocation_ = sessionLocationFromStr(sessionLocationStr);
   closeServerSessionsOnExit_ = closeServerSessionsOnExitFromStr(closeSessionsOnExitStr);
}

ConfigSource SessionServerSettings::configSource() const
{
   if (optionsFile_ == adminConfFile())
      return ConfigSource::Admin;
   else
      return ConfigSource::User;
}

void SessionServerSettings::save(const std::vector<SessionServer>& servers,
                                 SessionLocation sessionLocation,
                                 CloseServerSessions closeServerSessionsOnExit)
{
   // do not attempt to save settings if this is admin config
   if (configSource() == ConfigSource::Admin)
      return;

   json::Object configObj;
   json::Array serversArray;
   for (const SessionServer& server : servers)
   {
      json::Object serverObj;
      serverObj["name"] = string_utils::systemToUtf8(server.name());
      serverObj["url"] = string_utils::systemToUtf8(server.url());
      serverObj["isDefault"] = server.isDefault();
      serverObj["allowPathMapping"] = server.allowPathMapping();

      json::Array pathMapsArray;
      for (const SessionServerPathMapping& mapping : server.pathMappings())
      {
         json::Object mappingObj;
         mappingObj["localPath"] = mapping.localPath();
         mappingObj["remotePath"] = mapping.remotePath();
         pathMapsArray.push_back(mappingObj);
      }
      serverObj["pathMappings"] = pathMapsArray;

      serversArray.push_back(serverObj);
   }

   configObj["servers"] = serversArray;
   configObj["defaultSessionLocation"] = sessionLocationToStr(sessionLocation);
   configObj["closeServerSessionsOnExit"] = closeServerSessionsOnExitToStr(closeServerSessionsOnExit);

   Error error = core::writeStringToFile(optionsFile_, configObj.write());
   if (error)
   {
      LOG_ERROR(error);
      LOG_ERROR_MESSAGE("Could not save session server settings");
      return;
   }

   servers_ = servers;
   sessionLocation_ = sessionLocation;
   closeServerSessionsOnExit_ = closeServerSessionsOnExit;

   // notify listeners that the save has completed
   onSaveSignal_();
}

boost::signals2::scoped_connection SessionServerSettings::addSaveHandler(const boost::function<void()>& onSave)
{
   return onSaveSignal_.connect(onSave);
}

} // namespace desktop
} // namespace rstudio
