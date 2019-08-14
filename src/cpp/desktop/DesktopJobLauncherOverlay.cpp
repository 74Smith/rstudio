/*
 * DesktopJobLauncherOverlay.cpp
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

#include "DesktopJobLauncherOverlay.hpp"

#include <boost/algorithm/string.hpp>

#include <core/Thread.hpp>

#include <QNetworkCookie>
#include <QWebEngineCookieStore>

#include "DesktopWebView.hpp"
#include "RemoteDesktopSessionLauncherOverlay.hpp"

namespace rstudio {
namespace desktop {

using namespace rstudio::core;

#define kServerConnectSucceeded "ServerConnectSucceeded"
#define kServerConnectFailed    "ServerConnectFailed"

class JobLauncherImpl : public QObject
{
public:
   explicit JobLauncherImpl(MainWindow* pMainWindow) :
      pMainWindow_(pMainWindow),
      authenticating_(false)
   {
      connect(profile_.cookieStore(),
              &QWebEngineCookieStore::cookieAdded,
              this,
              &JobLauncherImpl::onCookieAdded);
   }

   void startLauncherJobStatusStream(const std::string& jobId)
   {
      Error error = ensureSessionServerSet();
      if (error)
      {
         LOG_ERROR(error);
      }
   }

   void stopLauncherJobStatusStream(const std::string& jobId)
   {
      Error error = ensureSessionServerSet();
      if (error)
      {
         LOG_ERROR(error);
      }
   }

   void controlLauncherJob(const std::string& jobId,
                           const std::string& operation)
   {
      Error error = ensureSessionServerSet();
      if (error)
      {
         LOG_ERROR(error);
      }
   }

   void submitLauncherJob(const std::string& launcherJobJson)
   {
      Error error = ensureSessionServerSet();
      if (error)
      {
         LOG_ERROR(error);
      }
   }

   void validateJobsConfig()
   {
      Error error = ensureSessionServerSet();
      if (error)
      {
         LOG_ERROR(error);
      }
   }

   void getJobContainerUser()
   {
      Error error = ensureSessionServerSet();
      if (error)
      {
         LOG_ERROR(error);
      }
   }

   void setSessionServer(const SessionServer& sessionServer)
   {
      if (pMainWindow_->isRemoteDesktop() &&
          pMainWindow_->getRemoteDesktopSessionLauncher()->sessionServer() == sessionServer)
      {
         // no need to connect to the server if this is a remote session that is already connected
         return;
      }

      RECURSIVE_LOCK_MUTEX(mutex_)
      {
         sessionServer_ = sessionServer;

         if (!isSignedIn())
         {
            signIn();
         }
      }
      END_LOCK_MUTEX
   }

private:
   Error ensureSessionServerSet()
   {
      RECURSIVE_LOCK_MUTEX(mutex_)
      {
         if (!sessionServer_.has_value())
         {
            return systemError(boost::system::errc::invalid_argument,
                               "Desktop Launcher method invoked before setting a Session Server",
                               ERROR_LOCATION);
         }
      }
      END_LOCK_MUTEX

      return Success();
   }

   void onCookieAdded(const QNetworkCookie& cookie)
   {
      std::string cookieName = cookie.name().toStdString();
      if (cookieName == "user-id" ||
          cookieName == "csrf-token" ||
          cookieName == "persist-auth")
      {
         RECURSIVE_LOCK_MUTEX(mutex_)
         {
            authCookies_[sessionServer_->label() + "." + cookieName] = cookie;

            if (authenticating_)
            {
               closeAuthWindow();
               deliverEvent(kServerConnectSucceeded);
            }
         }
         END_LOCK_MUTEX
      }
   }

   void signIn()
   {
      authenticating_ = true;

      std::string authUrl = sessionServer_->url();
      if (!boost::ends_with(authUrl, "/"))
         authUrl += "/";
      authUrl += "auth-sign-in";

      // open a browser window and navigate to the sign in url so that
      // future requests to the server are properly authenticated
      pAuthWindow_ = boost::make_shared<WebView>(&profile_, QStringLiteral("Sign in"), nullptr, true);

      connect(pAuthWindow_.get(),
              &QWebEngineView::loadFinished,
              this,
              &JobLauncherImpl::onAuthUrlLoaded);

      connect(pAuthWindow_.get(),
              &WebView::onClose,
              this,
              &JobLauncherImpl::onAuthWindowClosed);

      pAuthWindow_->load(QUrl(QString::fromStdString(authUrl)));
      pAuthWindow_->show();
      pAuthWindow_->activateWindow();
   }

   bool isSignedIn()
   {
      // check to see if we have an auth cookie for this session server
      auto iter = authCookies_.find(sessionServer_->label() + ".user-id");
      if (iter == authCookies_.end())
         return false;

      // if we do, we need to make sure it's not expired (or expiring soon)
      const QNetworkCookie& cookie = iter->second;
      return !isCookieExpiringSoon(cookie);
   }

   bool isCookieExpiringSoon(const QNetworkCookie& cookie)
   {
      std::string cookieValue = cookie.value().toStdString();

      // if for some reason we cannot read the cookie, it's not valid
      // which means it's essentially expired
      if (cookieValue.empty())
         return true;

      std::vector<std::string> cookieParts;
      boost::split(cookieParts, cookieValue, boost::is_any_of("|"));

      if (cookieParts.size() >= 2)
      {
         const std::string& expirationStrEncoded = cookieParts[1];
         std::string expirationStr = http::util::urlDecode(expirationStrEncoded);
         boost::posix_time::ptime expiration = http::util::parseHttpDate(expirationStr);

         return (boost::posix_time::microsec_clock::universal_time() +
                 boost::posix_time::minutes(1) > expiration);
      }

      return true;
   }

   void onAuthUrlLoaded(bool success)
   {
      if (!success)
      {
         RECURSIVE_LOCK_MUTEX(mutex_)
         {
            closeAuthWindow();
         }
         END_LOCK_MUTEX

         deliverEvent(kServerConnectFailed);
      }
   }

   void onAuthWindowClosed()
   {
      RECURSIVE_LOCK_MUTEX(mutex_)
      {
         if (authenticating_)
         {
            // user closed the window before properly authenticating
            authenticating_ = false;
            deliverEvent(kServerConnectFailed);
         }
      }
      END_LOCK_MUTEX
   }

   void closeAuthWindow()
   {
      authenticating_ = false;

      if (pAuthWindow_)
      {
         pAuthWindow_->stop();
         pAuthWindow_->close();
      }
   }

   void deliverEvent(const std::string& eventType)
   {
      pMainWindow_->webView()->page()->runJavaScript(
            QString::fromUtf8("window.desktopHooks.onLauncherServerEvent('") +
            QString::fromStdString(eventType) +
            QString::fromUtf8("');"));
   }

   boost::recursive_mutex mutex_;

   MainWindow* pMainWindow_;

   QWebEngineProfile profile_;
   boost::optional<SessionServer> sessionServer_;
   boost::shared_ptr<WebView> pAuthWindow_;

   std::map<std::string, QNetworkCookie> authCookies_;

   bool authenticating_;
};

JobLauncher::JobLauncher(MainWindow* pMainWindow)
{
   pImpl_.reset(new JobLauncherImpl(pMainWindow));
}

void JobLauncher::startLauncherJobStatusStream(const std::string& jobId)
{
   pImpl_->startLauncherJobStatusStream(jobId);
}

void JobLauncher::stopLauncherJobStatusStream(const std::string& jobId)
{
   pImpl_->stopLauncherJobStatusStream(jobId);
}

void JobLauncher::controlLauncherJob(const std::string& jobId,
                                     const std::string& operation)
{
   pImpl_->controlLauncherJob(jobId, operation);
}

void JobLauncher::submitLauncherJob(const std::string& launcherJobJson)
{
   pImpl_->submitLauncherJob(launcherJobJson);
}

void JobLauncher::validateJobsConfig()
{
   pImpl_->validateJobsConfig();
}

void JobLauncher::getJobContainerUser()
{
   pImpl_->getJobContainerUser();
}

void JobLauncher::setSessionServer(const SessionServer& sessionServer)
{
   pImpl_->setSessionServer(sessionServer);
}

} // namespace desktop
} // namespace rstudio
