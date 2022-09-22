/*
 * DesktopJobLauncherOverlay.cpp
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

#include "DesktopJobLauncherOverlay.hpp"

#include <boost/algorithm/string.hpp>
#include <boost/enable_shared_from_this.hpp>
#include <boost/function.hpp>

#include <core/DistributedEvents.hpp>
#include <core/http/AsyncClient.hpp>
#include <core/http/CSRFToken.hpp>
#include <core/http/TcpIpAsyncClient.hpp>
#include <core/http/TcpIpAsyncClientSsl.hpp>
#include <core/http/TcpIpAsyncServer.hpp>
#include <core/http/URL.hpp>
#include <core/http/AuthCookies.hpp>
#include <core/json/JsonRpc.hpp>
#include <core/StringUtils.hpp>
#include <core/system/Environment.hpp>
#include <core/Thread.hpp>

#include <QNetworkCookie>
#include <QWebEngineCookieStore>

#include "pro/DesktopOptionsPro.hpp"
#include "DesktopWebView.hpp"
#include "RemoteDesktopSessionLauncherOverlay.hpp"

namespace rstudio {
namespace desktop {

using namespace rstudio::core;
using namespace boost::placeholders;

#define kServerConnectSucceeded        "ServerConnectSucceeded"
#define kServerConnectFailed           "ServerConnectFailed"
#define kJobStatusStreamFailure        "JobStatusStreamFailure"
#define kJobOutputStreamFailure        "JobOutputStreamFailure"
#define kJobControlSuccess             "JobControlSuccess"
#define kJobControlFailure             "JobControlFailure"
#define kJobsEnabled                   "JobsEnabled"
#define kJobsDisabled                  "JobsDisabled"
#define kJobSubmitSuccess              "JobSubmitSuccess"
#define kJobSubmitFailure              "JobSubmitFailure"
#define kGetContainerUserSuccess       "GetContainerUserSuccess"
#define kGetContainerUserFailure       "GetContainerUserFailure"
#define kLauncherServerSettingsChanged "LauncherServerSettingsChanged"

class JobLauncherImpl : public QObject,
                        public boost::enable_shared_from_this<JobLauncherImpl>
{
public:
   explicit JobLauncherImpl(MainWindow* pMainWindow);
   ~JobLauncherImpl();

   Error initialize();

   void startLauncherJobStatusStream(const std::string& jobId);
   void stopLauncherJobStatusStream(const std::string& jobId);
   void startLauncherJobOutputStream(const std::string& jobId);
   void stopLauncherJobOutputStream(const std::string& jobId);
   void controlLauncherJob(const std::string& jobId,
                           const std::string& operation);
   void submitLauncherJob(const json::Object& jobObj);
   void validateJobsConfig();
   void getJobContainerUser();
   bool setSessionServer(const SessionServer& sessionServer);
   void signIn();
   int getProxyPortNumber();
   SessionServer getLauncherServer();
   std::map<std::string, QNetworkCookie> getCookies();

private:
   static void onSettingsSavedCallback(const boost::weak_ptr<JobLauncherImpl>& weakPtr)
   {
      if (boost::shared_ptr<JobLauncherImpl> instance = weakPtr.lock())
      {
         instance->onSettingsSaved();
      }
   }
   void onSettingsSaved();

   static void onRpcConnectionCallback(const boost::weak_ptr<JobLauncherImpl>& weakPtr,
                                       boost::shared_ptr<http::AsyncConnection> pConnection)
   {
      if (boost::shared_ptr<JobLauncherImpl> instance = weakPtr.lock())
      {
         instance->onRpcConnection(pConnection);
      }
   }
   void onRpcConnection(boost::shared_ptr<http::AsyncConnection> pConnection);

   static void onRpcErrorCallback(const boost::weak_ptr<JobLauncherImpl>& weakPtr,
                                  const Error& error,
                                  const std::string& errorEvent)
   {
      if (boost::shared_ptr<JobLauncherImpl> instance = weakPtr.lock())
      {
         instance->onRpcError(error, errorEvent);
      }
   }
   void onRpcError(const Error& error,
                   const std::string& errorEvent);

   static void onRpcResponseCallback(const boost::weak_ptr<JobLauncherImpl>& weakPtr,
                                     const std::string& endpoint,
                                     const http::Response& response,
                                     const std::string& successEvent,
                                     const std::string& failureEvent)
   {
      if (boost::shared_ptr<JobLauncherImpl> instance = weakPtr.lock())
      {
         instance->onRpcResponse(endpoint, response, successEvent, failureEvent);
      }
   }
   void onRpcResponse(const std::string& endpoint,
                      const http::Response& response,
                      const std::string& successEvent,
                      const std::string& failureEvent);

   static void onAuthRefreshTimerCallback(const boost::weak_ptr<JobLauncherImpl>& weakPtr,
                                          const boost::system::error_code& ec)
   {
      if (boost::shared_ptr<JobLauncherImpl> instance = weakPtr.lock())
      {
         instance->onAuthRefreshTimer(ec);
      }
   }
   void onAuthRefreshTimer(const boost::system::error_code& ec);

   Error ensureSessionServerSet();
   bool jobsEnabled();
   void startStream(const std::string& jobId,
                    const std::string& rpcEndpoint,
                    std::map<std::string, boost::shared_ptr<http::IAsyncClient>>& streamMap,
                    const std::string& streamFailureEvent,
                    const boost::function<void(const json::Object&)>& onStreamObject);
   void removeStream(const std::string& jobId,
                     std::map<std::string, boost::shared_ptr<http::IAsyncClient>>& streamMap);
   void submitRpcRequest(const std::string& rpcEndpoint,
                         const json::Array& params,
                         const http::ResponseHandler& onResponse,
                         const http::ErrorHandler& onError);
   void onCookieAdded(const QNetworkCookie& cookie);
   void onLocalCookieAdded(const QNetworkCookie& cookie);
   bool signedIn();
   bool isCookieExpiringSoon(const QNetworkCookie& cookie);
   void onAuthUrlLoaded(bool success);
   void onAuthWindowClosed();
   void closeAuthWindow();
   void deliverEvent(const std::string& eventType,
                     const std::string& details = std::string());
   void constructRequest(const std::string& uri,
                         const std::string& method,
                         http::Request* pRequest);
   void constructRemoteRequest(const std::string& uri,
                               const std::string& method,
                               http::Request* pRequest);
   void constructRemoteRequest(const std::string& uri,
                               const http::Request& requestToCopy,
                               http::Request* pRequest);
   void constructRemoteDistributedEventRequest(const std::string& baseUrl,
                                               const std::string& uri,
                                               const std::string& method,
                                               http::Request* pRequest);
   void constructLocalRequest(const std::string& uri,
                              const std::string& method,
                              http::Request* pRequest);
   void addRequestCookie(const QNetworkCookie& cookie,
                         http::Request* pRequest);
   void constructRpcRequest(const std::string& uri,
                            const json::Array& params,
                            http::Request* pRequest);
   void constructDistributedEventRequest(const json::Object& distributedEventObj,
                                         const std::string& baseUrl,
                                         http::Request* pRequest);
   boost::shared_ptr<http::IAsyncClient> createClient(const http::Request& request);
   boost::shared_ptr<http::IAsyncClient> createClient(const http::Request& request,
                                                      const std::string& baseUrl);
   void deliverDistributedEvent(const DistributedEvent& event);

   template <typename T>
   bool parseRpcResponse(const std::string& endpoint,
                         const http::Response& response,
                         T* pOutVal)
   {
      json::JsonRpcResponse rpcResponse;
      return parseRpcResponseImpl(endpoint, response, pOutVal, &rpcResponse);
   }

   template <typename T, typename U>
   bool parseRpcResponse(const std::string& endpoint,
                         const http::Response& response,
                         T* pOutVal,
                         const std::string& fieldName,
                         U* pOutField)
   {
      json::JsonRpcResponse rpcResponse;
      if (!parseRpcResponseImpl(endpoint, response, pOutVal, &rpcResponse))
         return false;

      Error error = rpcResponse.getField(fieldName, pOutField);
      if (error)
      {
         LOG_ERROR_MESSAGE(endpoint + " endpoint returned unexpected result: " + response.body());
         LOG_ERROR(error);
         return false;
      }

      return true;
   }

   template <typename T>
   bool parseRpcResponseImpl(const std::string& endpoint,
                             const http::Response& response,
                             T* pOutVal,
                             json::JsonRpcResponse* pRpcResponse)
   {
      if (response.statusCode() != http::status::Ok)
      {
         LOG_ERROR_MESSAGE(endpoint + " endpoint returned unexpected status " +
                           response.statusMessage() + " - " + response.body());
         return false;
      }

      if (!json::JsonRpcResponse::parse(response.body(), pRpcResponse))
      {
         LOG_ERROR_MESSAGE(endpoint + " endpoint returned unexpected payload: " + response.body());
         return false;
      }

      if (json::isType<T>(pRpcResponse->result()))
      {
         *pOutVal = pRpcResponse->result().getValue<T>();
         return true;
      }
      else
      {
         LOG_ERROR_MESSAGE(endpoint + " endpoint returned unexpected result: " +
                              pRpcResponse->result().write());
         return false;
      }
   }

   boost::recursive_mutex mutex_;
   http::TcpIpAsyncServer rpcRouteServer_;
   boost::shared_ptr<boost::asio::deadline_timer> pAuthRefreshTimer_;

   QWebEngineProfile profile_;
   boost::shared_ptr<WebView> pAuthWindow_;
   std::map<std::string, QNetworkCookie> authCookies_;
   std::map<std::string, QNetworkCookie> localSessionAuthCookies_;

   boost::optional<SessionServer> sessionServer_;
   boost::optional<bool> jobsEnabled_;

   std::map<std::string, boost::shared_ptr<http::IAsyncClient>> statusStreams_;
   std::map<std::string, boost::shared_ptr<http::IAsyncClient>> outputStreams_;

   boost::signals2::scoped_connection saveHandlerConnection_;

   MainWindow* pMainWindow_;
   bool authenticating_;
   bool localSession_;
};

JobLauncherImpl::JobLauncherImpl(MainWindow* pMainWindow) :
      rpcRouteServer_("Desktop RPC Router", "rpc_route"),
      pMainWindow_(pMainWindow),
      authenticating_(false),
      localSession_(false)
{
   // listen for changes to the cookie store so we know
   // when the user has signed in to any remote servers
   connect(profile_.cookieStore(),
           &QWebEngineCookieStore::cookieAdded,
           this,
           &JobLauncherImpl::onCookieAdded);

   // connect to the main page's cookie store and save those cookies as well
   // this will ensure we also have access to the main window's cookies
   QWebEngineProfile* pProfile = pMainWindow_->getPageProfile();
   connect(pProfile->cookieStore(), &QWebEngineCookieStore::cookieAdded,
           this, &JobLauncherImpl::onLocalCookieAdded);
   localSession_ = !pMainWindow_->isRemoteDesktop();
}

JobLauncherImpl::~JobLauncherImpl()
{
   RECURSIVE_LOCK_MUTEX(mutex_)
   {
      if (pAuthRefreshTimer_)
         pAuthRefreshTimer_->cancel();

      rpcRouteServer_.stop();
      rpcRouteServer_.waitUntilStopped();

      // we must ensure all client sockets are completely disposed
      // before destroying the underlying IO service object, or boost
      // will crash on Windows
      for (const auto& pair : statusStreams_)
      {
         pair.second->close();
      }
      statusStreams_.clear();

      for (const auto& pair : outputStreams_)
      {
         pair.second->close();
      }
      outputStreams_.clear();
   }
   END_LOCK_MUTEX
}

Error JobLauncherImpl::initialize()
{
   // add a save handler so we can notify the client whenever session server settings change
   saveHandlerConnection_ = sessionServerSettings().addSaveHandler(
            boost::bind(&JobLauncherImpl::onSettingsSavedCallback,
                        weak_from_this()));

   // start a server to listen for RPC requests that need to be proxied
   // this is used by the session in cases where it cannot call to the desktop frame
   Error error = rpcRouteServer_.init("localhost", "0");
   if (error)
      return error;

   rpcRouteServer_.setDefaultHandler(boost::bind(&JobLauncherImpl::onRpcConnectionCallback,
                                                 weak_from_this(),
                                                 _1));

   return rpcRouteServer_.run();
}

void JobLauncherImpl::startLauncherJobStatusStream(const std::string& jobId)
{
   RECURSIVE_LOCK_MUTEX(mutex_)
   {
      auto onJobStatusObject = [this](const json::Object& jobStatusObject)
      {
         std::string jobId;
         Error error = json::readObject(jobStatusObject, "jobId", jobId);
         if (error)
         {
            LOG_ERROR(error);
            return;
         }

         std::string endpoint = "/job_launcher_rpc/get_job";

         json::Array params;
         params.push_back(json::Value(jobId));

         boost::shared_ptr<json::Object> pJobStatusObj = boost::make_shared<json::Object>();
         *pJobStatusObj = jobStatusObject.getValue<json::Object>();

         boost::weak_ptr<JobLauncherImpl> weakPtr = weak_from_this();
         auto onResponse = [=](const http::Response& response)
         {
            boost::shared_ptr<JobLauncherImpl> sharedPtr = weakPtr.lock();
            if (!sharedPtr)
               return;

            bool success = false;
            json::Object jobObj;

            if (!sharedPtr->parseRpcResponse(endpoint, response, &success, "job", &jobObj) || !success)
            {
               RECURSIVE_LOCK_MUTEX(sharedPtr->mutex_)
               {
                  sharedPtr->deliverEvent(kJobStatusStreamFailure);
               }
               END_LOCK_MUTEX
               return;
            }

            (*pJobStatusObj)["job"] = jobObj;

            DistributedEvent event(DistEvtLauncherJobStatusChanged, *pJobStatusObj);
            sharedPtr->deliverDistributedEvent(event);
         };

         auto onError = boost::bind(&JobLauncherImpl::onRpcErrorCallback,
                                    weak_from_this(),
                                    _1,
                                    kJobStatusStreamFailure);

         submitRpcRequest(endpoint, params, onResponse, onError);
      };

      startStream(jobId,
                  "/job_launcher_rpc/status_stream",
                  statusStreams_,
                  kJobStatusStreamFailure,
                  onJobStatusObject);
   }
   END_LOCK_MUTEX
}

void JobLauncherImpl::stopLauncherJobStatusStream(const std::string& jobId)
{
   RECURSIVE_LOCK_MUTEX(mutex_)
   {
      Error error = ensureSessionServerSet();
      if (error)
      {
         LOG_ERROR(error);
         return;
      }

      removeStream(jobId, statusStreams_);
   }
   END_LOCK_MUTEX
}

void JobLauncherImpl::startLauncherJobOutputStream(const std::string& jobId)
{
   RECURSIVE_LOCK_MUTEX(mutex_)
   {
      boost::weak_ptr<JobLauncherImpl> weakPtr = weak_from_this();
      auto onJobOutputObject = [=](const json::Object& jobOutput)
      {
         boost::shared_ptr<JobLauncherImpl> sharedPtr = weakPtr.lock();
         if (!sharedPtr)
            return;

         DistributedEvent event(DistEvtLauncherJobOutput, jobOutput.getObject());
         sharedPtr->deliverDistributedEvent(event);
      };

      startStream(jobId,
                  "/job_launcher_rpc/output_stream",
                  outputStreams_,
                  kJobOutputStreamFailure,
                  onJobOutputObject);
   }
   END_LOCK_MUTEX
}

void JobLauncherImpl::stopLauncherJobOutputStream(const std::string& jobId)
{
   RECURSIVE_LOCK_MUTEX(mutex_)
   {
      Error error = ensureSessionServerSet();
      if (error)
      {
         LOG_ERROR(error);
         return;
      }

      removeStream(jobId, outputStreams_);
   }
   END_LOCK_MUTEX
}

void JobLauncherImpl::controlLauncherJob(const std::string& jobId,
                                         const std::string& operation)
{
   std::string endpoint = "/job_launcher_rpc/control_job";

   json::Array params;
   params.push_back(json::Value(jobId));
   params.push_back(json::Value(operation));

   auto onResponse = boost::bind(&JobLauncherImpl::onRpcResponseCallback,
                                 weak_from_this(),
                                 endpoint,
                                 _1,
                                 kJobControlSuccess,
                                 kJobControlFailure);

   auto onError = boost::bind(&JobLauncherImpl::onRpcErrorCallback,
                              weak_from_this(),
                              _1,
                              kJobControlFailure);

   submitRpcRequest(endpoint, params, onResponse, onError);
}

void JobLauncherImpl::submitLauncherJob(const json::Object& jobObj)
{
   std::string endpoint = "/job_launcher_rpc/submit_job";

   json::Array params;
   params.push_back(jobObj);

   auto onResponse = boost::bind(&JobLauncherImpl::onRpcResponseCallback,
                                 weak_from_this(),
                                 endpoint,
                                 _1,
                                 kJobSubmitSuccess,
                                 kJobSubmitFailure);

   auto onError = boost::bind(&JobLauncherImpl::onRpcErrorCallback,
                              weak_from_this(),
                              _1,
                              kJobSubmitFailure);

   submitRpcRequest(endpoint, params, onResponse, onError);
}

void JobLauncherImpl::validateJobsConfig()
{
   RECURSIVE_LOCK_MUTEX(mutex_)
   {
      // return cached value indicating if jobs are enabled for the server (if we have one)
      if (jobsEnabled_.has_value())
      {
         deliverEvent(jobsEnabled_.get() ? kJobsEnabled : kJobsDisabled);
         return;
      }

      std::string endpoint = "/job_launcher_rpc/jobs_feature_available";
      json::Array params;

      boost::weak_ptr<JobLauncherImpl> weakPtr = weak_from_this();
      auto onResponse = [=](const http::Response& response)
      {
         boost::shared_ptr<JobLauncherImpl> sharedPtr = weakPtr.lock();
         if (!sharedPtr)
            return;

         RECURSIVE_LOCK_MUTEX(sharedPtr->mutex_)
         {
            bool jobsEnabled = false;
            if (!sharedPtr->parseRpcResponse<bool>(endpoint, response, &jobsEnabled))
            {
               sharedPtr->deliverEvent(kJobsDisabled);
               return;
            }

            jobsEnabled_ = jobsEnabled;
            sharedPtr->deliverEvent(jobsEnabled ? kJobsEnabled : kJobsDisabled);
         }
         END_LOCK_MUTEX
      };

      auto onError = boost::bind(&JobLauncherImpl::onRpcErrorCallback,
                                 weak_from_this(),
                                 _1,
                                 kJobsDisabled);

      submitRpcRequest(endpoint, params, onResponse, onError);
   }
   END_LOCK_MUTEX
}

void JobLauncherImpl::getJobContainerUser()
{
   std::string endpoint = "/job_launcher_rpc/get_user_details";
   json::Array params;

   boost::weak_ptr<JobLauncherImpl> weakPtr = weak_from_this();
   auto onResponse = [=](const http::Response& response)
   {
      boost::shared_ptr<JobLauncherImpl> sharedPtr = weakPtr.lock();
      if (!sharedPtr)
         return;

      RECURSIVE_LOCK_MUTEX(sharedPtr->mutex_)
      {
         json::Object userDetails;
         if (!sharedPtr->parseRpcResponse<json::Object>(endpoint, response, &userDetails))
         {
            sharedPtr->deliverEvent(kGetContainerUserFailure);
            return;
         }

         std::string jsonStr = userDetails.write();
         sharedPtr->deliverEvent(kGetContainerUserSuccess, jsonStr);
      }
      END_LOCK_MUTEX
   };

   auto onError = boost::bind(&JobLauncherImpl::onRpcErrorCallback,
                              weak_from_this(),
                              _1,
                              kGetContainerUserFailure);

   submitRpcRequest(endpoint, params, onResponse, onError);
}

bool JobLauncherImpl::setSessionServer(const SessionServer& sessionServer)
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
      jobsEnabled_ = boost::none;

      return signedIn();
   }
   END_LOCK_MUTEX

   return true;
}

void JobLauncherImpl::signIn()
{
   RECURSIVE_LOCK_MUTEX(mutex_)
   {
      authenticating_ = true;

      std::string authUrl = sessionServer_->url();
      if (!boost::ends_with(authUrl, "/"))
         authUrl += "/";
      authUrl += "auth-sign-in?isRdp=1";

      // open a browser window and navigate to the sign in url so that
      // future requests to the server are properly authenticated
      // we stop any existing view first to make sure we don't destroy it from under itself
      if (pAuthWindow_)
         pAuthWindow_->stop();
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

int JobLauncherImpl::getProxyPortNumber()
{
   RECURSIVE_LOCK_MUTEX(mutex_)
   {
      return rpcRouteServer_.localEndpoint().port();
   }
   END_LOCK_MUTEX

   // keep compiler happy
   return 0;
}

SessionServer JobLauncherImpl::getLauncherServer()
{
   RECURSIVE_LOCK_MUTEX(mutex_)
   {
      if (sessionServer_.has_value())
      {
         // get the latest version of this session server object
         // so the client can get the most up-to-date mappings
         SessionServer server = sessionServer_.get();
         for (const SessionServer& sessionServer : sessionServerSettings().servers())
         {
            if (server == sessionServer)
            {
               return sessionServer;
            }
         }
      }
   }
   END_LOCK_MUTEX

   return SessionServer("", "");
}

std::map<std::string, QNetworkCookie> JobLauncherImpl::getCookies()
{
   RECURSIVE_LOCK_MUTEX(mutex_)
   {
      return authCookies_;
   }
   END_LOCK_MUTEX

   // keep compiler happy
   return std::map<std::string, QNetworkCookie>();
}

Error JobLauncherImpl::ensureSessionServerSet()
{
   if (!sessionServer_.has_value())
   {
      return systemError(boost::system::errc::invalid_argument,
                         "Desktop Launcher method invoked before setting a Session Server",
                         ERROR_LOCATION);
   }

   return Success();
}

bool JobLauncherImpl::jobsEnabled()
{
   // if for some reason we haven't checked if jobs are enabled
   // then we will assume that they are so the caller can at least
   // attempt to perform the desired action
   if (!jobsEnabled_.has_value())
      return true;

   return jobsEnabled_.get();
}

void JobLauncherImpl::startStream(const std::string& jobId,
                                  const std::string& rpcEndpoint,
                                  std::map<std::string, boost::shared_ptr<http::IAsyncClient>>& streamMap,
                                  const std::string& streamFailureEvent,
                                  const boost::function<void(const json::Object&)>& onStreamObject)
{
   Error error = ensureSessionServerSet();
   if (error)
   {
      LOG_ERROR(error);
      return;
   }

   if (!jobsEnabled() || !signedIn())
      return;

   // if we already have a stream for this job id running, do not start another
   if (streamMap.find(jobId) != streamMap.end())
      return;

   json::Array params;
   params.push_back(json::Value(std::string())); // sessionId
   params.push_back(json::Value(jobId)); // jobId

   http::Request request;
   constructRpcRequest(rpcEndpoint, params, &request);

   boost::shared_ptr<http::IAsyncClient> pClient = createClient(request);

   boost::weak_ptr<JobLauncherImpl> weakPtr = weak_from_this();
   auto onResponse = [weakPtr, jobId, rpcEndpoint, streamFailureEvent, &streamMap]
                     (const http::Response& response)
   {
      boost::shared_ptr<JobLauncherImpl> sharedPtr = weakPtr.lock();
      if (!sharedPtr)
         return;

      LOG_ERROR_MESSAGE("Remote stream " + rpcEndpoint +
                        " ended unexpectedly with status " +
                        response.statusMessage());

      RECURSIVE_LOCK_MUTEX(sharedPtr->mutex_)
      {
         sharedPtr->removeStream(jobId, streamMap);
         sharedPtr->deliverEvent(streamFailureEvent);
      }
      END_LOCK_MUTEX
   };

   auto onError = [weakPtr, jobId, streamFailureEvent, &streamMap](const Error& error)
   {
      boost::shared_ptr<JobLauncherImpl> sharedPtr = weakPtr.lock();
      if (!sharedPtr)
         return;

      LOG_ERROR(error);

      RECURSIVE_LOCK_MUTEX(sharedPtr->mutex_)
      {
         sharedPtr->removeStream(jobId, streamMap);
         sharedPtr->deliverEvent(streamFailureEvent);
      }
      END_LOCK_MUTEX
   };

   auto onChunk = [weakPtr, jobId, streamFailureEvent, onStreamObject, &streamMap]
                  (const http::Response& response, const std::string& chunk) -> bool
   {
      boost::shared_ptr<JobLauncherImpl> sharedPtr = weakPtr.lock();
      if (!sharedPtr)
         return false;

      // each chunk should normally be one json object, but proxies like nginx can
      // rechunk HTTP chunked encoding as they please - regardless, each object
      // should come across on its own line
      std::vector<std::string> objects;
      boost::split(objects, chunk, boost::is_any_of("\n"));

      for (const std::string& object : objects)
      {
         if (object.empty())
            continue;

         json::Value val;
         Error error = val.parse(object);
         if (error)
         {
            log::logErrorMessage("Received invalid stream object: " + object, ERROR_LOCATION);
            LOG_ERROR(error);

            RECURSIVE_LOCK_MUTEX(sharedPtr->mutex_)
            {
               sharedPtr->removeStream(jobId, streamMap);
               sharedPtr->deliverEvent(streamFailureEvent);
            }
            END_LOCK_MUTEX

            return false;
         }

         if (!val.isObject())
         {
            LOG_ERROR_MESSAGE("Received invalid job status object: " + chunk);

            RECURSIVE_LOCK_MUTEX(sharedPtr->mutex_)
            {
               sharedPtr->removeStream(jobId, streamMap);
               sharedPtr->deliverEvent(streamFailureEvent);
            }
            END_LOCK_MUTEX

            return false;
         }

         onStreamObject(val.getObject());
      }

      return true;
   };

   streamMap[jobId] = pClient;

   pClient->execute(onResponse, onError, onChunk);
}

void JobLauncherImpl::removeStream(const std::string& jobId,
                                   std::map<std::string, boost::shared_ptr<http::IAsyncClient>>& streamMap)
{
   auto iter = streamMap.find(jobId);
   if (iter == streamMap.end())
      return;

   iter->second->close();
   streamMap.erase(iter);
}

void JobLauncherImpl::submitRpcRequest(const std::string& rpcEndpoint,
                                       const json::Array& params,
                                       const http::ResponseHandler& onResponse,
                                       const http::ErrorHandler& onError)
{
   RECURSIVE_LOCK_MUTEX(mutex_)
   {
      Error error = ensureSessionServerSet();
      if (error)
      {
         LOG_ERROR(error);
         return;
      }

      if (!jobsEnabled() || !signedIn())
         return;

      http::Request request;
      constructRpcRequest(rpcEndpoint, params, &request);

      boost::shared_ptr<http::IAsyncClient> pClient = createClient(request);
      pClient->execute(onResponse, onError);
   }
   END_LOCK_MUTEX
}

void JobLauncherImpl::onRpcResponse(const std::string& endpoint,
                                    const http::Response& response,
                                    const std::string& successEvent,
                                    const std::string& failureEvent)
{
   RECURSIVE_LOCK_MUTEX(mutex_)
   {
      if (response.statusCode() != http::status::Ok)
      {
         LOG_ERROR_MESSAGE(endpoint + " endpoint returned unexpected status " +
                           response.statusMessage() + " - " + response.body());

         deliverEvent(failureEvent);
         return;
      }

      deliverEvent(successEvent);
   }
   END_LOCK_MUTEX
}

void JobLauncherImpl::onRpcError(const Error& error,
                                 const std::string& errorEvent)
{
   LOG_ERROR(error);

   RECURSIVE_LOCK_MUTEX(mutex_)
   {
      deliverEvent(errorEvent);
   }
   END_LOCK_MUTEX
}

void JobLauncherImpl::onCookieAdded(const QNetworkCookie& cookie)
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
      RECURSIVE_LOCK_MUTEX(mutex_)
      {
         authCookies_[sessionServer_->label() + "." + cookieName] = cookie;

         bool hasAuthCookies = 
            authCookies_.count(sessionServer_->label() + "." + "user-id") > 0 &&
            authCookies_.count(sessionServer_->label() + "." + kCSRFTokenCookie) > 0 &&
            authCookies_.count(sessionServer_->label() + "." + "user-list-id") > 0;

         if (authenticating_ && hasAuthCookies)
         {
            closeAuthWindow();
            deliverEvent(kServerConnectSucceeded);

            // start a timer to continuously refresh our credentials for this server
            pAuthRefreshTimer_.reset(
                     new boost::asio::deadline_timer(rpcRouteServer_.ioService(),
                                                     boost::posix_time::seconds(45)));

            pAuthRefreshTimer_->async_wait(boost::bind(&JobLauncherImpl::onAuthRefreshTimerCallback,
                                                       weak_from_this(),
                                                       boost::asio::placeholders::error));
         }
      }
      END_LOCK_MUTEX
   }
}

void JobLauncherImpl::onLocalCookieAdded(const QNetworkCookie& cookie)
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
      RECURSIVE_LOCK_MUTEX(mutex_)
      {
         localSessionAuthCookies_[cookieName] = cookie;
      }
      END_LOCK_MUTEX
   }
}

void JobLauncherImpl::onAuthRefreshTimer(const boost::system::error_code& ec)
{
   if (ec == boost::asio::error::operation_aborted)
      return;

   RECURSIVE_LOCK_MUTEX(mutex_)
   {
      // create and send refresh credentials request
      http::Request request;
      constructRemoteRequest("/check_auth?refresh=1", "GET", &request);

      std::string sessionServer = sessionServer_->label();
      boost::shared_ptr<http::IAsyncClient> pClient = createClient(request);

      boost::weak_ptr<JobLauncherImpl> weakPtr = weak_from_this();
      auto restartAuthTimer = [weakPtr]()
      {
         boost::shared_ptr<JobLauncherImpl> sharedPtr = weakPtr.lock();
         if (!sharedPtr)
            return;

         boost::posix_time::time_duration refreshTime = desktop::optionsPro().getLauncherServerAuthRefreshSeconds();
         sharedPtr->pAuthRefreshTimer_->expires_from_now(refreshTime);
         sharedPtr->pAuthRefreshTimer_->async_wait(boost::bind(&JobLauncherImpl::onAuthRefreshTimerCallback,
                                                   sharedPtr->weak_from_this(),
                                                   boost::asio::placeholders::error));
      };

      auto onResponse = [weakPtr, restartAuthTimer, sessionServer](const http::Response& response)
      {
         boost::shared_ptr<JobLauncherImpl> sharedPtr = weakPtr.lock();
         if (!sharedPtr)
            return;

         // we got a response, so save the refreshed auth cookies
         RECURSIVE_LOCK_MUTEX(sharedPtr->mutex_)
         {
            for (const http::Header& header : response.getCookies())
            {
               QByteArray cookieStr = QByteArray::fromStdString(header.value);
               QList<QNetworkCookie> cookies = QNetworkCookie::parseCookies(cookieStr);
               for (const QNetworkCookie& cookie : cookies)
               {
                  sharedPtr->authCookies_[sessionServer + "." + cookie.name().toStdString()] = cookie;
               }
            }

            restartAuthTimer();
         }
         END_LOCK_MUTEX
      };

      auto onError = [weakPtr, restartAuthTimer](const Error& error)
      {
         boost::shared_ptr<JobLauncherImpl> sharedPtr = weakPtr.lock();
         if (!sharedPtr)
            return;

         LOG_ERROR(error);

         RECURSIVE_LOCK_MUTEX(sharedPtr->mutex_)
         {
            restartAuthTimer();
         }
         END_LOCK_MUTEX
      };

      pClient->execute(onResponse, onError);
   }
   END_LOCK_MUTEX
}

bool JobLauncherImpl::signedIn()
{
   // check to see if we have an auth cookie for this session server
   auto iter = authCookies_.find(sessionServer_->label() + ".user-id");
   if (iter == authCookies_.end())
      return false;

   // if we do, we need to make sure it's not expired (or expiring soon)
   const QNetworkCookie& cookie = iter->second;
   return !isCookieExpiringSoon(cookie);
}

bool JobLauncherImpl::isCookieExpiringSoon(const QNetworkCookie& cookie)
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

void JobLauncherImpl::onAuthUrlLoaded(bool success)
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

void JobLauncherImpl::onAuthWindowClosed()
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

void JobLauncherImpl::closeAuthWindow()
{
   authenticating_ = false;

   if (pAuthWindow_)
   {
      pAuthWindow_->stop();
      pAuthWindow_->close();
   }
}

void JobLauncherImpl::deliverEvent(const std::string& eventType,
                                   const std::string& details)
{
   QString script =
           QString::fromUtf8("window.desktopHooks.onLauncherServerEvent('") +
           QString::fromStdString(string_utils::jsLiteralEscape(eventType)) +
           QStringLiteral("', '") +
           QString::fromStdString(string_utils::jsLiteralEscape(details)) +
           QString::fromUtf8("');");

   // NOTE: invokeMethod() is used to ensure the javascript is executed
   // on the main thread, which is required by QT
   QMetaObject::invokeMethod(pMainWindow_,
                             "runJavaScript",
                             Qt::QueuedConnection,
                             Q_ARG(QString, script));
}

void JobLauncherImpl::constructRequest(const std::string& uri,
                                       const std::string& method,
                                       http::Request* pRequest)
{
   pRequest->setUri(uri);
   pRequest->setHeader("Connection", "close");
   pRequest->setMethod(method);
}

void JobLauncherImpl::constructRemoteRequest(const std::string& uri,
                                             const std::string& method,
                                             http::Request* pRequest)
{
   http::URL url(sessionServer_->url());

   std::string fullUri = url.path();
   fullUri += uri;

   constructRequest(fullUri, method, pRequest);

   pRequest->setHost(url.host());
   for (const auto& pair : authCookies_)
   {
      if (boost::starts_with(pair.first, sessionServer_->label() + "."))
      {
         addRequestCookie(pair.second, pRequest);
      }
   }
}

void JobLauncherImpl::constructRemoteRequest(const std::string& uri,
                                             const http::Request& requestToCopy,
                                             http::Request* pRequest)
{
   pRequest->assign(requestToCopy);

   http::URL url(sessionServer_->url());
   std::string fullUri = url.path();
   fullUri += uri;

   pRequest->setUri(fullUri);

   pRequest->setHost(http::URL(sessionServer_->url()).host());
   for (const auto& pair : authCookies_)
   {
      if (boost::starts_with(pair.first, sessionServer_->label() + "."))
      {
         addRequestCookie(pair.second, pRequest);
      }
   }
}

void JobLauncherImpl::constructRemoteDistributedEventRequest(const std::string& baseUrl,
                                                             const std::string& uri,
                                                             const std::string& method,
                                                             http::Request* pRequest)
{
   http::URL url(baseUrl);

   constructRequest(uri, method, pRequest);

   pRequest->setHost(url.host());
   for (const auto& pair : localSessionAuthCookies_)
   {
      addRequestCookie(pair.second, pRequest);
   }
}

void JobLauncherImpl::constructLocalRequest(const std::string& uri,
                                            const std::string& method,
                                            http::Request* pRequest)
{
   constructRequest(uri, method, pRequest);

   std::string loadedUrl = pMainWindow_->webView()->url().toString().toStdString();
   pRequest->setHost(http::URL(loadedUrl).host());

   for (const auto& pair : localSessionAuthCookies_)
   {
      addRequestCookie(pair.second, pRequest);
   }

   // add shared secret which is required for local session requests
   pRequest->setHeader("X-Shared-Secret", core::system::getenv("RS_SHARED_SECRET"));
}

void JobLauncherImpl::addRequestCookie(const QNetworkCookie& cookie,
                                       http::Request* pRequest)
{
   std::string cookieName = cookie.name().toStdString();
   std::string cookieValue = cookie.value().toStdString();
   pRequest->addCookie(cookieName, cookieValue);

   // for some RPCs, a CSRF token header is required that
   // matches the cookie so we go ahead and stamp that here
   if (cookieName == kCSRFTokenCookie)
   {
      pRequest->setHeader(kCSRFTokenHeader, cookieValue);
   }
}

void JobLauncherImpl::constructRpcRequest(const std::string& uri,
                                          const json::Array& params,
                                          http::Request* pRequest)
{
   json::JsonRpcRequest request;
   request.method = uri;
   request.params = params;

   constructRemoteRequest(uri, "POST", pRequest);
   pRequest->setBody(request.toJsonObject().write());
}

void JobLauncherImpl::constructDistributedEventRequest(const json::Object& distributedEventObj,
                                                       const std::string& baseUrl,
                                                       http::Request* pRequest)
{
   // deliver the distributed event directly to the session
   // normally this is delivered to the server which forwards it to the session
   // but since we already have the session url we can deliver it directly
   http::URL url(baseUrl);

   std::string basePath = url.path();
   if (boost::ends_with(basePath, "?launcher=1"))
      boost::replace_last(basePath, "?launcher=1", "");
   if (!boost::ends_with(basePath, "/"))
       basePath += "/";
   basePath += "rpc";

   if (localSession_)
      constructLocalRequest(basePath + kDistributedEventsEndpoint, "POST", pRequest);
   else
      constructRemoteDistributedEventRequest(baseUrl, basePath + kDistributedEventsEndpoint, "POST", pRequest);

   pRequest->setBody(distributedEventObj.write());
}

boost::shared_ptr<http::IAsyncClient> JobLauncherImpl::createClient(const http::Request& request)
{
   return createClient(request, sessionServer_->url());
}

boost::shared_ptr<http::IAsyncClient> JobLauncherImpl::createClient(const http::Request& request,
                                                                    const std::string& baseUrl)
{
   boost::shared_ptr<http::IAsyncClient> pClient;
   std::string hostStr, portStr;
   bool useSsl = false;

   http::URL url(baseUrl);
   hostStr = url.hostname();
   portStr = url.portStr();
   useSsl = url.protocol() == "https";

   if (useSsl)
   {
      pClient = boost::make_shared<http::TcpIpAsyncClientSsl>(rpcRouteServer_.ioService(),
                                                              hostStr,
                                                              portStr,
                                                              desktop::optionsPro().verifySslCerts());
   }
   else
   {
      pClient = boost::make_shared<http::TcpIpAsyncClient>(rpcRouteServer_.ioService(),
                                                           hostStr,
                                                           portStr);
   }

   pClient->request().assign(request);
   return pClient;
}

void JobLauncherImpl::deliverDistributedEvent(const DistributedEvent& event)
{
   json::Object eventObj;
   distributed_events::formatEventRequest(kDistEvtTargetSession,
                                          std::string(), //sessionId (unneeded)
                                          event,
                                          &eventObj);

   RECURSIVE_LOCK_MUTEX(mutex_)
   {
      std::string loadedUrl = pMainWindow_->webView()->url().toString().toStdString();

      http::Request request;
      constructDistributedEventRequest(eventObj, loadedUrl, &request);

      boost::shared_ptr<http::IAsyncClient> pClient = createClient(request, loadedUrl);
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
            if (jsonResponse.error().isObject())
            {
               // an error occurred while sending the distributed event
               LOG_ERROR_MESSAGE("Received error when sending distributed event: " +
                                 jsonResponse.error().write());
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
   END_LOCK_MUTEX
}

void JobLauncherImpl::onRpcConnection(boost::shared_ptr<http::AsyncConnection> pConnection)
{
   const http::Request& request = pConnection->request();

   if (boost::iequals(request.method(), "OPTIONS"))
   {
      // options request indicates that the browser is doing CORS checking
      // so instead of forwarding this upstream, just respond with CORS headers
      std::string origin = pConnection->request().headerValue("Origin");
      if (origin.empty())
         origin = "*";

      std::string requestHeaders = pConnection->request().headerValue("Access-Control-Request-Headers");
      if (requestHeaders.empty())
         requestHeaders = "*";

      pConnection->response().setHeader("Access-Control-Allow-Origin", origin);
      pConnection->response().setHeader("Access-Control-Allow-Headers", requestHeaders);
      pConnection->response().setHeader("Access-Control-Allow-Methods", "GET, POST, OPTIONS");
      pConnection->response().setHeader("Access-Control-Max-Age", "86400");
      pConnection->response().setHeader("Vary", "Origin");
      pConnection->response().setStatusCode(http::status::Ok);
      pConnection->writeResponse();
      return;
   }

   // strip off the root from the uri to transform it into the upstream uri
   // so we can send the request on to the session server
   std::string uri = request.uri();
   boost::replace_first(uri, "/rpc_route", std::string());

   http::Request upstreamRequest;
   constructRemoteRequest(uri, request, &upstreamRequest);

   // strip off the referer and origin from the request - since we were referred from localhost
   // this is almost assuredly incorrect
   upstreamRequest.removeHeader("Referer");
   upstreamRequest.removeHeader("Origin");

   boost::shared_ptr<http::IAsyncClient> pClient = createClient(upstreamRequest);

   auto onResponse = [=](const http::Response& response)
   {
      http::Header corsHeader("Access-Control-Allow-Origin", "*");
      pConnection->response().assign(response, {corsHeader});
      pConnection->writeResponse();
   };

   auto onError = [=](const Error& error)
   {
      LOG_ERROR(error);
      pConnection->response().setStatusCode(http::status::InternalServerError);
      pConnection->writeResponse();
   };

   pClient->execute(onResponse, onError);
}

void JobLauncherImpl::onSettingsSaved()
{
   RECURSIVE_LOCK_MUTEX(mutex_)
   {
      deliverEvent(kLauncherServerSettingsChanged);
   }
   END_LOCK_MUTEX
}

JobLauncher::JobLauncher(MainWindow* pMainWindow)
{
   pImpl_.reset(new JobLauncherImpl(pMainWindow));
}

Error JobLauncher::initialize()
{
   return pImpl_->initialize();
}

void JobLauncher::startLauncherJobStatusStream(const std::string& jobId)
{
   pImpl_->startLauncherJobStatusStream(jobId);
}

void JobLauncher::stopLauncherJobStatusStream(const std::string& jobId)
{
   pImpl_->stopLauncherJobStatusStream(jobId);
}

void JobLauncher::startLauncherJobOutputStream(const std::string& jobId)
{
   pImpl_->startLauncherJobOutputStream(jobId);
}

void JobLauncher::stopLauncherJobOutputStream(const std::string& jobId)
{
   pImpl_->stopLauncherJobOutputStream(jobId);
}

void JobLauncher::controlLauncherJob(const std::string& jobId,
                                     const std::string& operation)
{
   pImpl_->controlLauncherJob(jobId, operation);
}

void JobLauncher::submitLauncherJob(const json::Object& jobObj)
{
   pImpl_->submitLauncherJob(jobObj);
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

int JobLauncher::getProxyPortNumber()
{
   return pImpl_->getProxyPortNumber();
}

SessionServer JobLauncher::getLauncherServer()
{
   return pImpl_->getLauncherServer();
}

std::map<std::string, QNetworkCookie> JobLauncher::getCookies()
{
   return pImpl_->getCookies();
}

} // namespace desktop
} // namespace rstudio
