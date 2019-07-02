/*
 * RemoteDesktopSessionLauncher.cpp
 *
 * Copyright (C) 2019 by RStudio, Inc.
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

#include "RemoteDesktopSessionLauncher.hpp"

#include <QWebEngineCookieStore>

#include <core/http/TcpIpBlockingClient.hpp>
#include <core/http/TcpIpBlockingClientSsl.hpp>
#include <core/http/URL.hpp>

#include <core/json/JsonRpc.hpp>

#include <session/SessionWorkspaces.hpp>

#include "DesktopOptions.hpp"
#include "DesktopActivationOverlay.hpp"

#define RUN_DIAGNOSTICS_LOG(message) if (desktop::options().runDiagnostics()) \
             std::cout << (message) << std::endl;

using namespace rstudio::core;

namespace rstudio {
namespace desktop {

void RemoteDesktopSessionLauncher::launchFirstSession()
{
   pMainWindow_ = new MainWindow(QUrl(), true);
   pMainWindow_->setAttribute(Qt::WA_DeleteOnClose);
   pAppLaunch_->setActivationWindow(pMainWindow_);

   desktop::options().restoreMainWindowBounds(pMainWindow_);

   RUN_DIAGNOSTICS_LOG("\nConnected to R session, attempting to initialize...\n");

   // show the window (but don't if we are doing a --run-diagnostics)
   if (!options().runDiagnostics())
   {
      QWebEngineProfile* pProfile = pMainWindow_->getPageProfile();
      pProfile->setHttpCacheType(QWebEngineProfile::DiskHttpCache);
      connect(pProfile->cookieStore(), &QWebEngineCookieStore::cookieAdded,
              this, &RemoteDesktopSessionLauncher::onCookieAdded);

      finalPlatformInitialize(pMainWindow_);
      pMainWindow_->show();
      desktop::activation().setMainWindow(pMainWindow_);
      pAppLaunch_->activateWindow();

      // determine which session to load
      std::string sessionId;
      Error error = getSessionId(&sessionId);
      if (error)
      {
         LOG_ERROR(error);
         return;
      }

      // build a new new launch context
      QString host, port;
      QUrl url;
      buildLaunchContext(sessionId, &host, &port, &url);

      // load the session
      //pMainWindow_->loadUrl(url);
   }

   qApp->setQuitOnLastWindowClosed(true);
}

void RemoteDesktopSessionLauncher::onCookieAdded(const QNetworkCookie& cookie)
{
   std::string cookieName = cookie.name.toStdString();
   if (cookieName == "user-id" ||
       cookieName == "csrf-token" ||
       cookieName == "persist-auth")
   {
      authCookies_[cookieName] = cookie;
   }
}

std::string RemoteDesktopSessionLauncher::getWorkspacesUrl()
{
   std::string url = server_.getUrl();
   if (!boost::ends_with(url, "/"))
      url += "/";

   r_util::SessionScope scope = session::workspaces::workspacesSessionScope();
   std::string urlPath = r_util::urlPathForSessionScope(scope);

   return http::URL::complete(url, urlPath + "workspaces") + "/";
}

Error RemoteDesktopSessionLauncher::getSessionId(std::string* pSessionId)
{
   // check to see if a session already exists on the server
   http::URL url(getWorkspacesUrl() + "model");

   http::Request request;
   request.setHost(url.host());
   request.setUri(url.path());
   request.setMethod("GET");

   for (const auto& pair : authCookies_)
   {
      pair.second.
      request.addCookie(pair.second.value().toStdString());
   }

   http::Response response;
   if (url.protocol() == "https")
   {
      Error error = http::sendSslRequest(url.hostname(), url.portStr(), true, request, &response);
      if (error)
         return error;
   }
   else
   {
      Error error = http::sendRequest(url.hostname(), url.portStr(), request, &response);
      if (error)
         return error;
   }

   if (response.statusCode() == http::status::MovedTemporarily)
   {
      std::string signInUrl = response.headerValue("Location");
      pMainWindow_->loadUrl(QUrl(QString::fromStdString(signInUrl)));
   }
   else
   {
      json::Value val;
      Error error = json::parse(response.body(), ERROR_LOCATION, &val);
      if (error)
         return error;

      if (val.type() != json::ObjectType)
         return Error(json::errc::ParamTypeMismatch, ERROR_LOCATION);
   }

   return Success();
}

void RemoteDesktopSessionLauncher::closeAllSatellites()
{
   QWidgetList topLevels = QApplication::topLevelWidgets();
   for (auto pWindow : topLevels)
   {
      if (pWindow != pMainWindow_)
        pWindow->close();
   }
}

void RemoteDesktopSessionLauncher::buildLaunchContext(const std::string& sessionId,
                                                      QString* pHost,
                                                      QString* pPort,
                                                      QUrl* pUrl) const
{
   http::URL url(server_.getUrl());

   *pHost = QString::fromStdString(url.hostname());
   *pPort = QString::fromStdString(url.portStr());

   std::string sessionUri = "/s/" + sessionId + "/";
   *pUrl = QUrl(QString::fromUtf8("http://") + *pHost +
                QString::fromUtf8(":") + *pPort + QString::fromStdString(sessionUri));
}


} // namespace desktop
} // namespace rstudio
