/*
 * RemoteDesktopSessionLauncherOverlay.cpp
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

#include "RemoteDesktopSessionLauncherOverlay.hpp"

#include <QWebEngineCookieStore>

#include <core/http/TcpIpBlockingClient.hpp>
#include <core/http/TcpIpBlockingClientSsl.hpp>
#include <core/http/URL.hpp>

#include <core/json/JsonRpc.hpp>

#include "DesktopOptions.hpp"
#include "DesktopActivationOverlay.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace desktop {

void RemoteDesktopSessionLauncher::launchFirstSession()
{
   pMainWindow_ = new MainWindow(QUrl(QString::fromStdString(server_.url())), true);
   pMainWindow_->setAttribute(Qt::WA_DeleteOnClose);
   pMainWindow_->setRemoteDesktopSessionLauncher(this);
   pMainWindow_->setAppLauncher(pAppLaunch_);
   pAppLaunch_->setActivationWindow(pMainWindow_);

   desktop::options().restoreMainWindowBounds(pMainWindow_);

   // show the window (but don't if we are doing a --run-diagnostics)
   if (!options().runDiagnostics())
   {
      QWebEngineProfile* pProfile = pMainWindow_->getPageProfile();
      pProfile->setPersistentCookiesPolicy(QWebEngineProfile::AllowPersistentCookies);
      connect(pProfile->cookieStore(), &QWebEngineCookieStore::cookieAdded,
              this, &RemoteDesktopSessionLauncher::onCookieAdded);
      pProfile->cookieStore()->loadAllCookies();

      finalPlatformInitialize(pMainWindow_);
      pMainWindow_->show();
      desktop::activation().setMainWindow(pMainWindow_);
      pAppLaunch_->activateWindow();

      Error error = loadSession();
      if (error)
         handleLaunchError(error);
   }

   qApp->setQuitOnLastWindowClosed(true);
}

void RemoteDesktopSessionLauncher::onCookieAdded(const QNetworkCookie& cookie)
{
   std::string cookieName = cookie.name().toStdString();
   if (cookieName == "user-id" ||
       cookieName == "csrf-token" ||
       cookieName == "persist-auth")
   {
      authCookies_[cookieName] = cookie;
   }

   if (signingIn_ && authCookies_.count("user-id") > 0)
   {
      signingIn_ = false;

      // finish loading session
      Error error = loadSession();
      if (error)
         handleLaunchError(error);
   }
}

Error RemoteDesktopSessionLauncher::loadSession()
{
   std::string sessionUrl;
   Error error = getSessionUrl(&sessionUrl);
   if (error)
      return error;

   if (sessionUrl.empty())
   {
      LOG_DEBUG_MESSAGE("Canceling session load, no session URL returned");
      return Success();
   }

   // load the session
   LOG_DEBUG_MESSAGE("Loading session URL " + sessionUrl);
   QString qSessionUrl = QString::fromStdString(sessionUrl);
   pMainWindow_->loadUrl(QUrl(qSessionUrl));
   options().setLastRemoteSessionUrl(QString::fromStdString(server_.url()), qSessionUrl);

   return Success();
}

Error RemoteDesktopSessionLauncher::sendRequest(const http::Request& request,
                                                http::Response* pResponse)
{
   http::URL url(server_.url());

   if (url.protocol() == "https")
   {
      Error error = http::sendSslRequest(url.hostname(), url.portStr(), true, request, pResponse);
      if (error)
         return error;
   }
   else
   {
      Error error = http::sendRequest(url.hostname(), url.portStr(), request, pResponse);
      if (error)
         return error;
   }

   return Success();
}

void RemoteDesktopSessionLauncher::createRequest(const std::string& uri,
                                                 http::Request* pRequest)
{
   http::URL url(server_.url());

   pRequest->setHost(url.host());
   pRequest->setUri(uri);
   pRequest->setMethod("GET");

   for (const auto& pair : authCookies_)
   {
      pRequest->addCookie(pair.first, pair.second.value().toStdString());
   }
}

void RemoteDesktopSessionLauncher::showUserSignInPage(const http::Response& response)
{
   LOG_DEBUG_MESSAGE("Received unauthorized response. Redirecting user to sign in URL");
   signingIn_ = true;

   std::string signInUrl = response.headerValue("Location");
   pMainWindow_->loadUrl(QUrl(QString::fromStdString(signInUrl)));
}

WorkspacesRequestState RemoteDesktopSessionLauncher::getWorkspacesUrl()
{
   static std::string workspacesUrl;
   if (!workspacesUrl.empty())
   {
      return WorkspacesRequestState(true, workspacesUrl);
   }

   std::string url = server_.url();
   if (!boost::ends_with(url, "/"))
      url += "/";

   std::string homeUrl = url + "/home";

   http::Request request;
   createRequest("/home", &request);

   http::Response response;
   Error error = sendRequest(request, &response);
   if (error)
      return WorkspacesRequestState(error);

   if (response.statusCode() == http::status::MovedTemporarily)
   {
      showUserSignInPage(response);
      return WorkspacesRequestState(true);
   }
   else if (response.statusCode() == http::status::MovedPermanently)
   {
      workspacesUrl = response.headerValue("Location");
      if (!boost::ends_with(workspacesUrl, "/"))
         workspacesUrl += "/";

      return WorkspacesRequestState(true, workspacesUrl);
   }
   else if (response.statusCode() == http::status::NotFound)
   {
      // we allow a 404 response, which indicates that single session mode is in use
      // in that case, we will just connect straight to the server's root url
      return WorkspacesRequestState(false, std::string());
   }
   else
   {
      Error err = systemError(boost::system::errc::protocol_error,
                              "Received invalid response type from server: " + response.statusMessage(),
                              ERROR_LOCATION);
      return WorkspacesRequestState(err);
   }
}

Error RemoteDesktopSessionLauncher::getSessionUrl(std::string* pSessionUrl)
{
   // if we were instructed to load a specific URL
   // (such as if a project URL was passed to be loaded)
   // simply return it and load directly into it
   if (!sessionUrl_.empty())
   {
      *pSessionUrl = sessionUrl_;
      return Success();
   }

   // check to see if a session already exists on the server
   WorkspacesRequestState state = getWorkspacesUrl();
   if (state.error)
      return state.error;

   // if the user needs to auth, do not continue for now
   // (we will be reinvoked when auth has been captured)
   if (state.authenticating)
      return Success();

   if (!state.workspacesEnabled)
   {
      // if workspaces is not enabled, we can only connect to one session
      // since we are in single session mode - simply return the server url
      *pSessionUrl = server_.url();
      return Success();
   }

   const std::string& workspacesUrl = state.workspacesUrl;
   http::URL url(workspacesUrl + "model");

   http::Request request;
   createRequest(url.path(), &request);
   request.setHeader("Referer", workspacesUrl);

   LOG_DEBUG_MESSAGE("Getting session URL from " + url.absoluteURL());

   http::Response response;
   Error error = sendRequest(request, &response);
   if (error)
      return error;

   if (response.statusCode() == http::status::MovedTemporarily)
   {
      showUserSignInPage(response);
   }
   else if (response.statusCode() == http::status::Ok)
   {
      json::Value val;
      Error error = json::parse(response.body(), ERROR_LOCATION, &val);
      if (error)
         return error;

      if (val.type() != json::ObjectType)
         return Error(json::errc::ParamTypeMismatch, ERROR_LOCATION);

      json::Object obj = val.get_obj();

      json::Array sessions;
      std::string newSessionUrl;

      error = json::readObject(obj,
                               "sessions", &sessions,
                               "new_session_url", &newSessionUrl);
      if (error)
         return error;

      // if we were specifically told to create a new session, just return the new_session_url
      if (createNewSession_)
      {
         *pSessionUrl = newSessionUrl;
         return Success();
      }

      // connect to the last session available, or the previously visited session if it exists
      // if no sessions exist, we'll create a new one instead by returning the new_session_url
      std::string sessionUrl;
      std::string lastSessionUrl =
            options().lastRemoteSessionUrl(QString::fromStdString(server_.url())).toStdString();
      for (const json::Value& sessionVal : sessions)
      {
         if (sessionVal.type() != json::ObjectType)
         {
            LOG_ERROR_MESSAGE("Encountered invalid session json: " + json::write(sessionVal));
            continue;
         }

         json::Object sessionObj = sessionVal.get_obj();

         error = json::readObject(sessionObj,
                                  "url", &sessionUrl);
         if (error)
            return error;

         if (sessionUrl == lastSessionUrl)
            break;
      }

      *pSessionUrl = !sessionUrl.empty() ? sessionUrl : newSessionUrl;
   }
   else
   {
      return systemError(boost::system::errc::protocol_error,
                         "Received invalid response type from server: " + response.statusMessage(),
                         ERROR_LOCATION);
   }

   return Success();
}

void RemoteDesktopSessionLauncher::handleLaunchError(const Error& error)
{
   LOG_ERROR(error);

   // display the error to the user and inform them their session cannot be launched
   showError(pMainWindow_,
             QString::fromUtf8("Session Launch Error"),
             QString::fromUtf8("Could not connect to remote session"),
             QString::fromStdString(error.getProperty("description")));

   QTimer::singleShot(0, [this]{pMainWindow_->quit();});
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

} // namespace desktop
} // namespace rstudio
