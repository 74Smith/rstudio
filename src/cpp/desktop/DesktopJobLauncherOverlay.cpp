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

class JobLauncherImpl : public QObject
{
public:
   explicit JobLauncherImpl(MainWindow* pMainWindow) :
      pMainWindow_(pMainWindow)
   {
      connect(profile_.cookieStore(),
              &QWebEngineCookieStore::cookieAdded,
              this,
              &JobLauncherImpl::onCookieAdded);
   }

   Error startLauncherJobStatusStream(const std::string& jobId,
                                      const boost::function<void(bool)>& onSuccess,
                                      http::ErrorHandler& onError)
   {
      Error error = ensureSessionServerSet();
      if (error)
         return error;

      return Success();
   }

   Error stopLauncherJobStatusStream(const std::string& jobId,
                                     const boost::function<void (bool)>& onSuccess,
                                     http::ErrorHandler& onError)
   {
      Error error = ensureSessionServerSet();
      if (error)
         return error;

      return Success();
   }

   Error controlLauncherJob(const std::string& jobId,
                            const std::string& operation,
                            const boost::function<void(bool)>& onSuccess,
                            http::ErrorHandler& onError)
   {
      Error error = ensureSessionServerSet();
      if (error)
         return error;

      return Success();
   }

   Error submitLauncherJob(const core::json::Object& launcherJob,
                           const boost::function<void(const core::json::Object&)>& onSuccess,
                           http::ErrorHandler& onError)
   {
      Error error = ensureSessionServerSet();
      if (error)
         return error;

      return Success();
   }

   Error getJobs(const std::vector<std::string>& fields,
                 const std::vector<std::string>& statuses,
                 const std::vector<std::string>& tags,
                 const boost::function<void(const json::Array&)>& onSuccess,
                 http::ErrorHandler& onError)
   {
      Error error = ensureSessionServerSet();
      if (error)
         return error;

      return Success();
   }

   Error validateJobsConfig(const boost::function<void(bool)>& onSuccess,
                            http::ErrorHandler& onError)
   {
      Error error = ensureSessionServerSet();
      if (error)
         return error;

      return Success();
   }

   Error getJobContainerUser(const boost::function<void(const json::Object&)>& onSuccess,
                             http::ErrorHandler& onError)
   {
      Error error = ensureSessionServerSet();
      if (error)
         return error;

      return Success();
   }

   void setSessionServer(const SessionServer& sessionServer)
   {
      if (pMainWindow_->isRemoteDesktop() &&
          pMainWindow_->getRemoteDesktopSessionLauncher()->sessionServer() == sessionServer)
      {
         // no need to connect to the server if this is a remote session that is already connected
         return;
      }

      LOCK_MUTEX(mutex_)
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
      LOCK_MUTEX(mutex_)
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
         LOCK_MUTEX(mutex_)
         {
            authCookies_[sessionServer_->label() + "." + cookieName] = cookie;

            if (pAuthWindow_)
            {
               pAuthWindow_->stop();
               pAuthWindow_->close();
            }
         }
         END_LOCK_MUTEX
      }
   }

   void signIn()
   {
      std::string authUrl = sessionServer_->url();
      if (!boost::ends_with(authUrl, "/"))
         authUrl += "/";
      authUrl += "auth-sign-in";

      // open a browser window and navigate to the sign in url so that
      // future requests to the server are properly authenticated
      pAuthWindow_ = boost::make_shared<WebView>(&profile_, QStringLiteral("Sign in"), nullptr, true);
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

   boost::mutex mutex_;

   MainWindow* pMainWindow_;

   QWebEngineProfile profile_;
   boost::optional<SessionServer> sessionServer_;
   boost::shared_ptr<WebView> pAuthWindow_;

   std::map<std::string, QNetworkCookie> authCookies_;
};

JobLauncher::JobLauncher(MainWindow* pMainWindow)
{
   pImpl_.reset(new JobLauncherImpl(pMainWindow));
}

Error JobLauncher::startLauncherJobStatusStream(const std::string& jobId,
                                                const boost::function<void(bool)>& onSuccess,
                                                http::ErrorHandler& onError)
{
   return pImpl_->startLauncherJobStatusStream(jobId, onSuccess, onError);
}

Error JobLauncher::stopLauncherJobStatusStream(const std::string& jobId,
                                               const boost::function<void(bool)>& onSuccess,
                                               http::ErrorHandler& onError)
{
   return pImpl_->stopLauncherJobStatusStream(jobId, onSuccess, onError);
}

Error JobLauncher::controlLauncherJob(const std::string& jobId,
                                      const std::string& operation,
                                      const boost::function<void(bool)>& onSuccess,
                                      http::ErrorHandler& onError)
{
   return pImpl_->controlLauncherJob(jobId, operation, onSuccess, onError);
}

Error JobLauncher::submitLauncherJob(const core::json::Object& launcherJob,
                                     const boost::function<void(const core::json::Object&)>& onSuccess,
                                     http::ErrorHandler& onError)
{
   return pImpl_->submitLauncherJob(launcherJob, onSuccess, onError);
}

Error JobLauncher::getJobs(const std::vector<std::string>& fields,
                           const std::vector<std::string>& statuses,
                           const std::vector<std::string>& tags,
                           const boost::function<void(const json::Array&)>& onSuccess,
                           http::ErrorHandler& onError)
{
   return pImpl_->getJobs(fields, statuses, tags, onSuccess, onError);
}

Error JobLauncher::validateJobsConfig(const boost::function<void(bool)>& onSuccess,
                                      http::ErrorHandler& onError)
{
   return pImpl_->validateJobsConfig(onSuccess, onError);
}

Error JobLauncher::getJobContainerUser(const boost::function<void(const json::Object&)>& onSuccess,
                                       http::ErrorHandler& onError)
{
   return pImpl_->getJobContainerUser(onSuccess, onError);
}

void JobLauncher::setSessionServer(const SessionServer& sessionServer)
{
   pImpl_->setSessionServer(sessionServer);
}

} // namespace desktop
} // namespace rstudio
