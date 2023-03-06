/*
 * RemoteDesktopSessionLauncherOverlay.cpp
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

#include "RemoteDesktopSessionLauncherOverlay.hpp"

#include <QWebEngineCookieStore>

#include <core/StringUtils.hpp>

#include <core/http/TcpIpBlockingClient.hpp>
#include <core/http/TcpIpBlockingClientSsl.hpp>
#include <core/http/URL.hpp>
#include <core/http/CSRFToken.hpp>
#include <core/http/AuthCookies.hpp>

#include <core/json/JsonRpc.hpp>

#include "DesktopOptions.hpp"
#include "DesktopActivationOverlay.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace desktop {

void RemoteDesktopSessionLauncher::launchFirstSession(const core::FilePath& installPath,
                                                      bool devMode,
                                                      const QStringList& arguments)
{
   connect(&activation(), &DesktopActivation::launchFirstSession,
           this, &RemoteDesktopSessionLauncher::onLaunchFirstSession, Qt::QueuedConnection);
   connect(&activation(), &DesktopActivation::launchError,
           this, &RemoteDesktopSessionLauncher::onLaunchError, Qt::QueuedConnection);
   activation().getInitialLicense(arguments, installPath, devMode);
}

void RemoteDesktopSessionLauncher::onLaunchError(QString message)
{
   qApp->setQuitOnLastWindowClosed(true);
   if (!message.isEmpty())
   {
      QMessageBox errorMsg(safeMessageBoxIcon(QMessageBox::Critical),
                           desktop::activation().editionName(), message);
      errorMsg.addButton(QMessageBox::Close);
      errorMsg.setWindowFlag(Qt::WindowContextHelpButtonHint, false);
      errorMsg.exec();
   }

   if (pMainWindow_)
      pMainWindow_->quit();
   else
      qApp->exit(EXIT_FAILURE);
}

void RemoteDesktopSessionLauncher::onLaunchFirstSession()
{
   pMainWindow_ = new MainWindow(QUrl(QString::fromStdString(server_.url())), true);
   pMainWindow_->setAttribute(Qt::WA_DeleteOnClose);
   pMainWindow_->setRemoteDesktopSessionLauncher(this);
   pMainWindow_->setAppLauncher(pAppLaunch_);
   pMainWindow_->setWindowTitle(QString::fromStdString("Connect to " + server_.label()));
   pAppLaunch_->setActivationWindow(pMainWindow_);

   desktop::options().restoreMainWindowBounds(pMainWindow_);

   // show the window (but don't if we are doing a --run-diagnostics)
   if (!options().runDiagnostics())
   {
      QWebEngineProfile* pProfile = pMainWindow_->getPageProfile();

      // load auth cookies from settings
      QList<QNetworkCookie> cookies = optionsPro().useTempCookies() ?
               options().tempAuthCookies() :
               options().authCookies();

      for (const QNetworkCookie& cookie : cookies)
      {
         LOCK_MUTEX(mutex_)
         {
            if (server_.cookieBelongs(cookie))
            {
               std::string cookieName = cookie.name().toStdString();
               authCookies_[cookieName] = cookie;

               // set the cookie on the webprofile so the browser has auth cookies
               // we need to fix up the domain to ensure we don't use a subdomain specifier
               // (like .colorado.rstudio.com), because if we do, QT will get confused and
               // send this cookie we are adding in addition to the newly refreshed cookies in
               // any HTTP responses, which can cause problems where we send stale cookies
               QNetworkCookie cookieCopy = cookie;
               QUrl serverUrl = QString::fromStdString(server_.url());
               cookieCopy.setDomain(QString());

               pProfile->cookieStore()->setCookie(cookieCopy, serverUrl);
            }
         }
         END_LOCK_MUTEX
      }

      // make sure to delete the temporary auth cookies, if that's what we used
      // we don't want to keep these around, since they are session cookies,
      // but when we were invoked we were given these cookies to match the
      // other desktop process that launched us
      if (optionsPro().useTempCookies())
      {
         options().setTempAuthCookies(QList<QNetworkCookie>{});
      }

      // connect to the in memory cookie store so we can determine when the user has finished signing in
      connect(pProfile->cookieStore(), &QWebEngineCookieStore::cookieAdded,
              this, &RemoteDesktopSessionLauncher::onCookieAdded);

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

std::map<std::string, QNetworkCookie> RemoteDesktopSessionLauncher::getCookies()
{
   LOCK_MUTEX(mutex_)
   {
      return authCookies_;
   }
   END_LOCK_MUTEX

   // keep compiler happy
   return std::map<std::string, QNetworkCookie>();
}

void RemoteDesktopSessionLauncher::onCookieAdded(const QNetworkCookie& cookie)
{
   std::string cookieName = cookie.name().toStdString();
   if (cookieName == kUserIdCookie ||
       cookieName == kCSRFTokenCookie ||
       cookieName == kPersistAuthCookie ||
       cookieName == kUserListCookie ||
       cookieName == std::string(kUserIdCookie) + std::string(kLegacyCookieSuffix) ||
       cookieName == std::string(kCSRFTokenCookie) + std::string(kLegacyCookieSuffix) ||
       cookieName == std::string(kUserListCookie) + std::string(kLegacyCookieSuffix) ||
       cookieName == std::string(kPersistAuthCookie) + std::string(kLegacyCookieSuffix))
   {
      bool hasAuthCookies = false;

      LOCK_MUTEX(mutex_)
      {
         authCookies_[cookieName] = cookie;

         // we do not consider persist-auth as a required cookie as it is optional
         hasAuthCookies =
               (authCookies_.count(kUserIdCookie) > 0 || authCookies_.count(std::string(kUserIdCookie) + std::string(kLegacyCookieSuffix)) > 0) &&
               (authCookies_.count(kCSRFTokenCookie) > 0 || authCookies_.count(std::string(kCSRFTokenCookie) + std::string(kLegacyCookieSuffix)) > 0) &&
               (authCookies_.count(kUserListCookie) > 0 || authCookies_.count(std::string(kUserListCookie) + std::string(kLegacyCookieSuffix)) > 0);
      }
      END_LOCK_MUTEX

      if (signingIn_ && hasAuthCookies)
      {
         // the user was signing in, but now auth cookies are present (meaning they signed in)
         // attempt to continue loading into the session
         signingIn_ = false;
         Error error = loadSession();
         if (error)
            handleLaunchError(error);
      }
   }
   else
   {
      // we do not care about cookies unrelated to sign in
      return;
   }
}

Error RemoteDesktopSessionLauncher::loadSession()
{
   SessionInfo sessionInfo;
   Error error = getSessionInfo(&sessionInfo);
   if (error)
      return error;

   if (sessionInfo.url.empty())
   {
      LOG_DEBUG_MESSAGE("Canceling session load, no session URL returned");
      return Success();
   }

   if (!sessionInfo.running && sessionInfo.launcherSession)
   {
      error = startLauncherSession(sessionInfo);
      if (error)
         return error;
   }
   else
   {
      // load the session
      LOG_DEBUG_MESSAGE("Loading session URL " + sessionInfo.url);
      QString qSessionUrl = QString::fromStdString(sessionInfo.url);
      QUrl url(qSessionUrl);
      QWebEngineHttpRequest request(url);
      request.setHeader("RS-WORKSPACES-URL", workspacesUrl_.c_str());
      pMainWindow_->loadRequest(request);
      options().setLastRemoteSessionUrl(QString::fromStdString(server_.url()), qSessionUrl);
   }

   return Success();
}

Error RemoteDesktopSessionLauncher::startLauncherSession(const SessionInfo& sessionInfo)
{
   WorkspacesRequestState state = getWorkspacesUrl();
   if (state.error)
      return state.error;

   // if the user needs to auth, do not continue for now
   // (we will be reinvoked when auth has been captured)
   if (state.authenticating)
      return Success();

   if (!state.workspacesEnabled)
   {
      // if workspaces is not enabled, we should not be attempting to start a launcher session
      return systemError(boost::system::errc::protocol_error,
                         "Attempted to start a launcher session, but workspaces is not enabled",
                         ERROR_LOCATION);
   }

   std::string launcherUrl = state.workspacesUrl;
   boost::replace_last(launcherUrl, "workspaces/", "launcher/js/launcher.js");

   LOG_DEBUG_MESSAGE("Prompting user for launcher session info");

   std::string baseUrl = state.workspacesUrl + "rdplaunch.htm";
   std::string url = baseUrl;
   if (!sessionInfo.sessionId.empty())
      url += ("?sessionId=" + sessionInfo.sessionId);

   pMainWindow_->loadUrl(QUrl(QString::fromStdString(url)));

   auto onUrlChanged = [=](const QUrl& url)
   {
      // if we are ever redirected back to the home page for any reason
      // redirect the user to create a new launcher session by showing them
      // the rdplaunch page instead (as we don't want to show the user the home
      // page UI in remote desktop mode)
      if (url.toString().toStdString() == state.workspacesUrl)
      {
         pMainWindow_->loadUrl(QUrl(QString::fromStdString(baseUrl)));
      }
      else
      {
         options().setLastRemoteSessionUrl(QString::fromStdString(server_.url()),
                                           url.toString(QUrl::RemoveQuery));
      }
   };
   connect(pMainWindow_, &MainWindow::urlChanged, onUrlChanged);

   return Success();
}

Error RemoteDesktopSessionLauncher::sendRequest(const http::Request& request,
                                                http::Response* pResponse)
{
   http::URL url(server_.url());

   if (url.protocol() == "https")
   {
      Error error = http::sendSslRequest(url.hostname(),
                                         url.portStr(),
                                         desktop::optionsPro().verifySslCerts(),
                                         desktop::optionsPro().getSessionServerConnectionTimeoutSeconds(),
                                         request,
                                         pResponse);
      if (error)
         return error;
   }
   else
   {
      Error error = http::sendRequest(url.hostname(),
                                      url.portStr(),
                                      desktop::optionsPro().getSessionServerConnectionTimeoutSeconds(),
                                      request,
                                      pResponse);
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

   LOCK_MUTEX(mutex_)
   {
      for (const auto& pair : authCookies_)
      {
         pRequest->addCookie(pair.first, pair.second.value().toStdString());
      }
   }
   END_LOCK_MUTEX
}

void RemoteDesktopSessionLauncher::showUserSignInPage(const http::Response& response)
{
   LOG_DEBUG_MESSAGE("Received unauthorized response. Redirecting user to sign in URL");
   signingIn_ = true;

   std::string signInUrl = response.headerValue("Location");

   // remove the model part of the redirect - if the user ever attempts to navigate back
   // then we'd prefer them to see the workspaces page instead of the scary looking JSON model
   // note that the URL is encoded, so %2F represents a /
   boost::replace_last(signInUrl, "%2Fmodel", "%2F");

   // indicate that this request is coming from RDP
   signInUrl = http::util::addQueryParam(signInUrl, "isRdp=1");

   // finally, show sign in page
   pMainWindow_->loadUrl(QUrl(QString::fromStdString(signInUrl)));
}

WorkspacesRequestState RemoteDesktopSessionLauncher::getWorkspacesUrl()
{
   if (!workspacesUrl_.empty())
   {
      return WorkspacesRequestState(true, workspacesUrl_);
   }

   http::URL url(server_.url());
   std::string path = url.path();

   if (!boost::ends_with(path, "/"))
      path += "/";

   std::string homeUri = path + "home";

   http::Request request;
   createRequest(homeUri, &request);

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
      workspacesUrl_ = response.headerValue("Location");
      if (!boost::ends_with(workspacesUrl_, "/"))
         workspacesUrl_ += "/";

      return WorkspacesRequestState(true, workspacesUrl_);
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

Error RemoteDesktopSessionLauncher::getSessionInfo(SessionInfo* pSessionInfo)
{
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
      pSessionInfo->url = server_.url();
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
      Error error = val.parse(response.body());
      if (error)
         return Error(error.getName(), error.getCode(), "Failed to parse response.", error, ERROR_LOCATION);

      if (!val.isObject())
         return Error(json::errc::ParamTypeMismatch, ERROR_LOCATION);

      json::Object obj = val.getObject();

      json::Array sessions;
      std::string newSessionUrl;

      error = json::readObject(obj,
                               "sessions", sessions,
                               "new_session_url", newSessionUrl);
      if (error)
         return error;

      error = json::getOptionalParam(obj, "launcher_sessions", false, &pSessionInfo->launcherSession);
      if (error)
         return error;

      // if we were specifically told to create a new session, just return the new_session_url
      if (createNewSession_)
      {
         pSessionInfo->url = newSessionUrl;
         return Success();
      }

      // connect to the last session available, the previously visited session if it exists,
      // or the specific session url we were instructed to load
      boost::optional<SessionInfo> lastSession;
      std::string lastSessionUrl =
            options().lastRemoteSessionUrl(QString::fromStdString(server_.url())).toStdString();
      for (const json::Value& sessionVal : sessions)
      {
         if (!sessionVal.isObject())
         {
            LOG_ERROR_MESSAGE("Encountered invalid session json: " + sessionVal.write());
            continue;
         }

         json::Object sessionObj = sessionVal.getObject();

         bool running = false;
         std::string sessionUrl, sessionId, workbench;
         error = json::readObject(sessionObj,
                                  "url", sessionUrl,
                                  "id", sessionId,
                                  "running", running,
                                  "workbench", workbench);
         if (error)
            return error;

         // do not attempt to load into non-RStudio sessions
         if (workbench != "RStudio")
            continue;

         if ((sessionUrl_.empty() && sessionUrl == lastSessionUrl) ||
              sessionUrl == sessionUrl_)
         {
            pSessionInfo->url = sessionUrl;
            pSessionInfo->sessionId = sessionId;
            pSessionInfo->running = running;

            break;
         }

         SessionInfo info = { sessionUrl, sessionId, pSessionInfo->launcherSession, running };
         lastSession = info;
      }

      // if no sessions exist and we were not told to connect to a specific one,
      // we'll create a new one instead by returning the new_session_url
      if (pSessionInfo->url.empty())
      {
         if (lastSession)
         {
            // a session does exist already - reconnect to it
            *pSessionInfo = lastSession.get();
         }
         else
         {
            // no sessions exist - either create a new one, or connect
            // to the session we were explicitly told to
            pSessionInfo->url = sessionUrl_.empty() ? newSessionUrl : sessionUrl_;
         }
      }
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
   failedToLaunch_ = true;
   pMainWindow_->hide();

   LOG_ERROR(error);

   // display the error to the user and inform them their session cannot be launched
   showError(nullptr,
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

void RemoteDesktopSessionLauncher::closeOnSignOut()
{
   auto onUrlChanged = [=](const QUrl& url)
   {
      // register a handler to close the application when we sign out
      if (url.toString().toStdString().find("auth-sign-out") ||
          url.toString().toStdString().find("auth-sign-in"))
      {
         // because we have signed out, we need to make sure we clear out our auth cookies
         // to ensure they are not persisted to disk
         LOCK_MUTEX(mutex_)
         {
            authCookies_.clear();
         }
         END_LOCK_MUTEX

         // initiate close - we will be restarted again to load the server anew
         pMainWindow_->close();
      }
   };

   connect(pMainWindow_, &MainWindow::urlChanged, onUrlChanged);
}

} // namespace desktop
} // namespace rstudio
