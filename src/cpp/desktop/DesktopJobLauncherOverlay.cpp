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
#include <boost/enable_shared_from_this.hpp>

#include <core/DistributedEvents.hpp>
#include <core/http/AsyncClient.hpp>
#include <core/http/CSRFToken.hpp>
#include <core/http/TcpIpAsyncClient.hpp>
#include <core/http/TcpIpAsyncClientSsl.hpp>
#include <core/http/URL.hpp>
#include <core/json/JsonRpc.hpp>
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
#define kJobStatusStreamFailure "JobStatusStreamFailure"

class JobLauncherImpl : public QObject,
                        public boost::enable_shared_from_this<JobLauncherImpl>
{
public:
   explicit JobLauncherImpl(MainWindow* pMainWindow) :
      pMainWindow_(pMainWindow),
      authenticating_(false)
   {
      // listen for changes to the cookie store so we know
      // we the user has signed in to any remote servers
      connect(profile_.cookieStore(),
              &QWebEngineCookieStore::cookieAdded,
              this,
              &JobLauncherImpl::onCookieAdded);

      // start a thread to work the io_service so we
      // get callbacks delivered for our web requests
      // start threads to handle processing of ioservice work items
      boost::shared_ptr<boost::thread> pIoServiceThread_(
               new boost::thread(&JobLauncherImpl::runServiceThread, this));
   }

   void startLauncherJobStatusStream(const std::string& jobId)
   {
      Error error = ensureSessionServerSet();
      if (error)
      {
         LOG_ERROR(error);
         return;
      }

      RECURSIVE_LOCK_MUTEX(mutex_)
      {
         if (!isSignedIn())
            return;
      }
      END_LOCK_MUTEX

      json::Array params;
      params.push_back(std::string()); // sessionId
      params.push_back(jobId); // jobId

      http::Request request;
      constructRpcRequest("/job_launcher_rpc/status_stream", params, &request);

      boost::shared_ptr<http::IAsyncClient> pClient = createClient(request);

      auto onResponse = [=](const http::Response& response)
      {
         LOG_ERROR_MESSAGE("Remote Job Status stream ended unexpectedly with status " +
                           response.statusMessage());
         deliverEvent(kJobStatusStreamFailure);
      };

      auto onError = [=](const Error& error)
      {
         LOG_ERROR(error);
         deliverEvent(kJobStatusStreamFailure);
      };

      auto onChunk = [=](const http::Response& response, const std::string& chunk) -> bool
      {
         // each chunk should normally be a job status, but proxies like nginx can
         // rechunk HTTP chunked encoding as they please - regardless, each job
         // should come across on its own line
         std::vector<std::string> jobs;
         boost::split(jobs, chunk, boost::is_any_of("\n"));

         for (const std::string& jobJson : jobs)
         {
            if (jobJson.empty())
               continue;

            json::Value val;
            Error error = json::parse(jobJson, ERROR_LOCATION, &val);
            if (error)
            {
               LOG_ERROR_MESSAGE("Received invalid job status object: " + chunk);
               LOG_ERROR(error);
               deliverEvent(kJobStatusStreamFailure);
               return false;
            }

            if (val.type() != json::ObjectType)
            {
               LOG_ERROR_MESSAGE("Received invalid job status object: " + chunk);
               deliverEvent(kJobStatusStreamFailure);
               return false;
            }

            DistributedEvent event(DistEvtLauncherJobStatusChanged, val.get_obj());
            deliverDistributedEvent(event);
         }

         return true;
      };

      pClient->execute(onResponse, onError, onChunk);
   }

   void stopLauncherJobStatusStream(const std::string& jobId)
   {
      Error error = ensureSessionServerSet();
      if (error)
      {
         LOG_ERROR(error);
         return;
      }
   }

   void controlLauncherJob(const std::string& jobId,
                           const std::string& operation)
   {
      Error error = ensureSessionServerSet();
      if (error)
      {
         LOG_ERROR(error);
         return;
      }
   }

   void submitLauncherJob(const std::string& launcherJobJson)
   {
      Error error = ensureSessionServerSet();
      if (error)
      {
         LOG_ERROR(error);
         return;
      }
   }

   void validateJobsConfig()
   {
      Error error = ensureSessionServerSet();
      if (error)
      {
         LOG_ERROR(error);
         return;
      }
   }

   void getJobContainerUser()
   {
      Error error = ensureSessionServerSet();
      if (error)
      {
         LOG_ERROR(error);
         return;
      }
   }

   bool setSessionServer(const SessionServer& sessionServer)
   {
      if (pMainWindow_->isRemoteDesktop() &&
          pMainWindow_->getRemoteDesktopSessionLauncher()->sessionServer() == sessionServer)
      {
         // no need to connect to the server if this is a remote session that is already connected
         return true;
      }

      RECURSIVE_LOCK_MUTEX(mutex_)
      {
         sessionServer_ = sessionServer;
         return isSignedIn();
      }
      END_LOCK_MUTEX

      return true;
   }

   void signIn()
   {
      RECURSIVE_LOCK_MUTEX(mutex_)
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
      END_LOCK_MUTEX
   }


private:
   void runServiceThread()
   {
      // create a work item to ensure that we do not exit when we run out
      // of callbacks to run - we want to keep running until process shutdown
      boost::asio::io_service::work work(ioService_);

      ioService_.run();
   }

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

               // start a timer to continuously refresh our credentials for this server
               pAuthRefreshTimer_.reset(
                        new boost::asio::deadline_timer(ioService_,
                                                        boost::posix_time::seconds(45)));

               pAuthRefreshTimer_->async_wait(boost::bind(&JobLauncherImpl::onAuthRefreshTimer,
                                                          shared_from_this(),
                                                          boost::asio::placeholders::error));
            }
         }
         END_LOCK_MUTEX
      }
   }

   void onAuthRefreshTimer(const boost::system::error_code& ec)
   {
      if (ec == boost::asio::error::operation_aborted)
         return;

      // create and send refresh credentials request
      http::Request request;
      constructRequest("/check_auth?refresh=1", "GET", &request);

      boost::shared_ptr<http::IAsyncClient> pClient = createClient(request);

      auto restartAuthTimer = [=]()
      {
         pAuthRefreshTimer_->expires_from_now(boost::posix_time::seconds(45));
         pAuthRefreshTimer_->async_wait(boost::bind(&JobLauncherImpl::onAuthRefreshTimer,
                                                    shared_from_this(),
                                                    boost::asio::placeholders::error));
      };

      auto onResponse = [=](const http::Response& response)
      {
         // we got a response, so save the refreshed auth cookies
         RECURSIVE_LOCK_MUTEX(mutex_)
         {
            for (const http::Header& header : response.getCookies())
            {
               QByteArray cookieStr = QByteArray::fromStdString(header.value);
               QList<QNetworkCookie> cookies = QNetworkCookie::parseCookies(cookieStr);
               for (const QNetworkCookie& cookie : cookies)
               {
                  authCookies_[sessionServer_->label() + "." + cookie.name().toStdString()] = cookie;
               }
            }

            restartAuthTimer();
         }
         END_LOCK_MUTEX
      };

      auto onError = [=](const Error& error)
      {
         LOG_ERROR(error);

         RECURSIVE_LOCK_MUTEX(mutex_)
         {
            restartAuthTimer();
         }
         END_LOCK_MUTEX
      };

      pClient->execute(onResponse, onError);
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
            bool deliver = authenticating_;
            closeAuthWindow();

            if (deliver)
               deliverEvent(kServerConnectFailed);
         }
         END_LOCK_MUTEX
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

   void constructRequest(const std::string& uri,
                         const std::string& method,
                         http::Request* pRequest)
   {
      pRequest->setUri(uri);
      pRequest->setHeader("Connection", "close");
      pRequest->setMethod(method);

      RECURSIVE_LOCK_MUTEX(mutex_)
      {
         pRequest->setHost(http::URL(sessionServer_->url()).hostname());

         for (const auto& pair : authCookies_)
         {
            if (boost::starts_with(pair.first, sessionServer_->label()))
            {
               std::string cookieName = pair.second.name().toStdString();
               std::string cookieValue = pair.second.value().toStdString();
               pRequest->addCookie(cookieName, cookieValue);

               // for some RPCs, a CSRF token header is required that
               // matches the cookie so we go ahead and stamp that here
               if (cookieName == "csrf-token")
               {
                  pRequest->setHeader(kCSRFTokenHeader, cookieValue);
               }
            }
         }
      }
      END_LOCK_MUTEX
   }

   void constructRpcRequest(const std::string& uri,
                            const json::Array& params,
                            http::Request* pRequest)
   {
      json::JsonRpcRequest request;
      request.method = uri;
      request.params = params;

      constructRequest(uri, "POST", pRequest);
      pRequest->setBody(json::write(request.toJsonObject()));
   }

   void constructDistributedEventRequest(const json::Object& distributedEventObj,
                                         http::Request* pRequest)
   {
      // deliver the distributed event directly to the session
      // normally this is delivered to the server which forwards it to the session
      // but since we already have the session url we can deliver it directly
      //
      // determine the address of the session we are connected to
      // whether that's a remote server session or a local session
      QUrl loadedUrl = pMainWindow_->webView()->url();
      http::URL url(loadedUrl.toString().toStdString());

      std::string basePath = url.path();
      if (!boost::ends_with(basePath, "/"))
          basePath += "/";
      basePath += "rpc";

      constructRequest(basePath + kDistributedEventsEndpoint, "POST", pRequest);
      pRequest->setBody(json::write(distributedEventObj));
   }

   boost::shared_ptr<http::IAsyncClient> createClient(const http::Request& request)
   {
      boost::shared_ptr<http::IAsyncClient> pClient;
      std::string hostStr, portStr;
      bool useSsl = false;

      RECURSIVE_LOCK_MUTEX(mutex_)
      {
         http::URL url(sessionServer_->url());
         hostStr = url.hostname();
         portStr = url.portStr();
         useSsl = url.protocol() == "https";
      }
      END_LOCK_MUTEX

      if (useSsl)
      {
         pClient = boost::make_shared<http::TcpIpAsyncClientSsl>(ioService_,
                                                                 hostStr,
                                                                 portStr,
                                                                 true);
      }
      else
      {
         pClient = boost::make_shared<http::TcpIpAsyncClient>(ioService_,
                                                              hostStr,
                                                              portStr);
      }

      pClient->request().assign(request);
      return pClient;
   }

   void deliverDistributedEvent(const DistributedEvent& event)
   {
      json::Object eventObj;
      distributed_events::formatEventRequest(kDistEvtTargetSession,
                                             std::string(), //sessionId (unneeded)
                                             event,
                                             &eventObj);

      http::Request request;
      constructDistributedEventRequest(eventObj, &request);

      boost::shared_ptr<http::IAsyncClient> pClient = createClient(request);

      auto onResponse = [=](const http::Response& response)
      {
         if (response.statusCode() != http::status::Ok)
         {
            LOG_ERROR_MESSAGE("Received invalid response when sending distributed event: " +
                              response.statusMessage() + " " + response.body());
            return;
         }

         json::JsonRpcResponse jsonResponse;
         if (json::JsonRpcResponse::parse(response.body(), &jsonResponse))
         {
            if (jsonResponse.error().type() == json::ObjectType)
            {
               // an error occurred while sending the distributed event
               LOG_ERROR_MESSAGE("Received error when sending distributed event: " +
                                 json::write(jsonResponse.error()));
            }
         }
      };

      auto onError = [=](const Error& error)
      {
         LOG_ERROR_MESSAGE("Could not send distributed event to " );
         LOG_ERROR(error);
      };

      pClient->execute(onResponse, onError);
   }

   boost::recursive_mutex mutex_;
   boost::asio::io_service ioService_;
   boost::shared_ptr<boost::thread> pIoServiceThread_;
   boost::shared_ptr<boost::asio::deadline_timer> pAuthRefreshTimer_;

   QWebEngineProfile profile_;
   boost::optional<SessionServer> sessionServer_;
   boost::shared_ptr<WebView> pAuthWindow_;
   std::map<std::string, QNetworkCookie> authCookies_;

   MainWindow* pMainWindow_;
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

bool JobLauncher::setSessionServer(const SessionServer& sessionServer)
{
   return pImpl_->setSessionServer(sessionServer);
}

void JobLauncher::signIn()
{
   pImpl_->signIn();
}

} // namespace desktop
} // namespace rstudio
