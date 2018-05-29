/*
 * ServerSpawnerRpc.cpp
 *
 * Copyright (C) 2018 by RStudio, Inc.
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

#include <core/http/AsyncClient.hpp>
#include <core/http/Request.hpp>

#include <server_core/SocketRpc.hpp>

#include <server/launcher/LauncherConstants.hpp>
#include <server/ServerOptionsOverlay.hpp>

#include <session/SessionConstants.hpp>

#include "ServerSessionRpc.hpp"
#include "ServerSpawner.hpp"
#include "ServerSpawnerRpc.hpp"

#define kRpcSpawnerSessionBaseUri  "spawner_session_rpc"

namespace rstudio {
namespace server {
namespace spawner {
namespace rpc {

namespace {

using namespace core;

bool getRequestParams(const http::Request& request,
                      std::string* pRpcMethod,
                      std::string* pSessionId,
                      std::string* pUsername)
{
   const std::string& uri = request.uri();

   std::vector<std::string> uriParts;
   boost::split(uriParts, uri, boost::is_any_of("/"));

   if (uriParts.size() < 4)
      return false;

   *pRpcMethod = uriParts.back();
   uriParts.pop_back();
   *pSessionId = uriParts.back();
   uriParts.pop_back();
   *pUsername = uriParts.back();
   uriParts.pop_back();

   // the next uri segment should be our hardcoded route
   // if it's not, this is an invalid uri
   if (uriParts.back() != kRpcSpawnerSessionBaseUri)
      return false;

   return true;
}

bool validateRpcRequest(boost::shared_ptr<core::http::AsyncConnection> pConnection,
                        json::JsonRpcRequest* pOutRequest = nullptr)
{
   // validate RPC request
   json::JsonRpcRequest jsonRequest;
   Error error = json::parseJsonRpcRequest(pConnection->request().body(),
                                           pOutRequest ? pOutRequest : &jsonRequest);
   if (error)
   {
      json::setJsonRpcError(error, &pConnection->response());
      pConnection->writeResponse();
      return false;
   }

   return true;
}

bool validateSpawnerRpcAuth(boost::shared_ptr<core::http::AsyncConnection> pConnection,
                            const std::string& username,
                            const std::string& requestUsername)
{
   // ensure that the request username is the same as the actual username
   // otherwise, ensure that the real user is trusted to be able to send RPC messages
   // to the target session (via presence of rpc secret key)
   if (username != requestUsername)
   {
      if (!pConnection->request().containsHeader(kServerRpcSecretHeader))
      {
         LOG_WARNING_MESSAGE("Spawner RPC " + pConnection->request().uri() +
                             " received on behalf of a different user, "
                             "but lacked permission. Actual user: " + username +
                             ", request user: " + requestUsername);

         pConnection->writeError(systemError(boost::system::errc::permission_denied, ERROR_LOCATION));
         return false;
      }
   }

   return true;
}

void onSpawnerRpcError(boost::shared_ptr<core::http::AsyncConnection> pConnection,
                       const Error& error)
{
   LOG_ERROR(error);

   json::setJsonRpcError(error, &pConnection->response());
   pConnection->writeResponse();
}

void forwardRpcToSession(boost::shared_ptr<core::http::AsyncConnection> pConnection,
                         const rstudio::spawner::SessionEndpoints& endpoints,
                         const std::string& rpcMethod,
                         const std::string& requestUsername,
                         const http::ResponseHandler& onResponse,
                         const http::ErrorHandler& onError)
{
   if (endpoints.size() == 0)
   {
      // could not find the session - is it running?
      json::JsonRpcResponse response;
      response.setResult(false);

      json::setJsonRpcResponse(response, &pConnection->response());
      pConnection->writeResponse();
      return;
   }

   // adjust URI to match session RPC endpoint
   boost::shared_ptr<http::Request> pSignedRequest = boost::make_shared<http::Request>();
   pSignedRequest->assign(pConnection->request());
   pSignedRequest->setUri("/rpc/" + rpcMethod);
   pSignedRequest->addHeader(kRStudioUserIdentityDisplay, requestUsername);

   // sign the request to ensure the session accepts it
   Error error = signRequest(*pSignedRequest);
   if (error)
   {
      LOG_ERROR(error);
      return;
   }

   // deliver RPC to session
   spawnerClient()->sendRequestToEndpoints(
            boost::make_shared<rstudio::spawner::SessionEndpoints>(endpoints),
            pSignedRequest, onResponse, onError);
}

void getSessionEndpoints(const std::string& sessionId,
                         const std::string& requestUsername,
                         const boost::function<void(const rstudio::spawner::SessionEndpoints&)>& onSuccess,
                         const http::ErrorHandler& onError)
{
   bool containerMode = !getServerStringOption(kSpawnerSessionsContainerImage).empty();

   if (containerMode)
   {
      Error error = spawner::spawnerClient()->getSessionEndpoints(sessionId,
                                                                  kContainerSessionDefaultPort,
                                                                  requestUsername,
                                                                  onSuccess,
                                                                  onError);
      if (error)
      {
         onError(error);
         return;
      }
   }
   else
   {
      Error error = spawner::spawnerClient()->getSessionEndpoints(sessionId,
                                                                  requestUsername,
                                                                  onSuccess,
                                                                  onError);
      if (error)
      {
         onError(error);
         return;
      }
   }
}

// forwards an RPC bound for a spawner session
void handleSessionRpc(const std::string& username,
                      boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   const http::Request& request = pConnection->request();

   if (!validateRpcRequest(pConnection))
      return;

   // read the session routing information from the request
   std::string rpcMethod;
   std::string sessionId;
   std::string requestUsername;
   if (!getRequestParams(request, &rpcMethod, &sessionId, &requestUsername))
   {
      LOG_WARNING_MESSAGE("Invalid Spawner Session RPC received: " + request.uri());
      pConnection->response().setStatusCode(http::status::BadRequest);
      pConnection->writeResponse();
      return;
   }

   if (!validateSpawnerRpcAuth(pConnection, username, requestUsername))
      return;

   http::ResponseHandler onResponse = [=](const http::Response& response)
   {
      pConnection->writeResponse(response);
   };

   http::ErrorHandler onError = boost::bind(onSpawnerRpcError, pConnection, _1);

   // get tcp endpoints for the requested session
   rstudio::spawner::SessionEndpoint sessionEndpoint;
   if (getCachedSessionEndpoint(sessionId, requestUsername, &sessionEndpoint))
   {
      forwardRpcToSession(pConnection, {sessionEndpoint}, rpcMethod, requestUsername, onResponse,
       [=](const Error& error)
       {
          // cached endpoint no longer works - try to get latest endpoints
          getSessionEndpoints(sessionId, requestUsername,
                              boost::bind(forwardRpcToSession, pConnection, _1,
                                          rpcMethod, requestUsername, onResponse, onError),
                              onError);
       });
   }
   else
   {
      getSessionEndpoints(sessionId, requestUsername,
                          boost::bind(forwardRpcToSession, pConnection, _1,
                                      rpcMethod, requestUsername, onResponse, onError),
                          onError);
   }
}

void killSession(const std::string& username,
                 boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   http::Response& response = pConnection->response();

   json::JsonRpcRequest jsonRequest;
   if (!validateRpcRequest(pConnection, &jsonRequest))
      return;

   // read request params
   std::string sessionId;
   std::string requestUsername;
   Error error = json::readParams(jsonRequest.params, &sessionId, &requestUsername);
   if (error)
   {
      json::setJsonRpcError(error, &response);
      pConnection->writeResponse();
      return;
   }

   if (!validateSpawnerRpcAuth(pConnection, username, requestUsername))
      return;

   auto onComplete = [=](bool success)
   {
      // return whether or not the kill was successful
      json::JsonRpcResponse response;
      response.setField("success", success);

      json::setJsonRpcResult(true, &pConnection->response());
      pConnection->writeResponse();
   };

   http::ErrorHandler onError = boost::bind(onSpawnerRpcError, pConnection, _1);

   // get the job for the session
   error = spawnerClient()->getSessionJob(sessionId, requestUsername,
    [=](const rstudio::spawner::impls::JobPtr& pJob)
    {
       if (pJob)
       {
          spawnerClient()->commandJob(pJob->id, requestUsername,
                                      rstudio::spawner::JobOperationKill,
           [=](bool success)
           {
              onComplete(success);
           }, onError);
       }
       else
       {
          onComplete(false);
       }
    }, onError);

   if (error)
   {
      onError(error);
      return;
   }
}

void getSessions(const std::string& username,
                 boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   http::Response& response = pConnection->response();

   json::JsonRpcRequest jsonRequest;
   if (!validateRpcRequest(pConnection, &jsonRequest))
      return;

   // read request params
   json::Array requestStatuses;
   std::string requestUsername;
   Error error = json::readParams(jsonRequest.params, &requestStatuses, &requestUsername);
   if (error)
   {
      json::setJsonRpcError(error, &response);
      pConnection->writeResponse();
      return;
   }

   std::vector<std::string> statuses;
   if (!json::fillVectorString(requestStatuses, &statuses))
   {
      json::setJsonRpcError(json::errors::typeMismatch(requestStatuses,
                                                       json::ArrayType,
                                                       ERROR_LOCATION),
                            &response);
      pConnection->writeResponse();
      return;
   }

   if (!validateSpawnerRpcAuth(pConnection, username, requestUsername))
      return;

   auto onComplete = [=](const json::Array& jobsArray)
   {
      json::JsonRpcResponse response;
      response.setField("sessions", jobsArray);
      response.setResult(true);

      json::setJsonRpcResponse(response, &pConnection->response());
      pConnection->writeResponse();
   };

   http::ErrorHandler onError = boost::bind(onSpawnerRpcError, pConnection, _1);

   getSpawnerSessions(requestUsername, statuses, onComplete, onError);
}

void getSpawnerInfo(const std::string& username,
                    boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   json::JsonRpcRequest jsonRequest;
   if (!validateRpcRequest(pConnection, &jsonRequest))
      return;

   http::ErrorHandler onError = boost::bind(onSpawnerRpcError, pConnection, _1);

   auto onComplete = [=](const json::Object& info)
   {
      json::Array clusters;
      json::Object version;

      Error error = json::readObject(info,
                                     "clusters", &clusters,
                                     "version", &version);
      if (error)
      {
         onError(error);
         return;
      }

      json::JsonRpcResponse response;
      response.setField("clusters", clusters);
      response.setField("version", version);
      response.setResult(true);

      json::setJsonRpcResponse(response, &pConnection->response());
      pConnection->writeResponse();
   };

   Error error = spawnerClient()->getInfo(username, onComplete, onError);
   if (error)
   {
      onError(error);
      return;
   }
}

void submitJob(const std::string& username,
               boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   json::JsonRpcRequest jsonRequest;
   if (!validateRpcRequest(pConnection, &jsonRequest))
      return;

   http::ErrorHandler onError = boost::bind(onSpawnerRpcError, pConnection, _1);

   json::Object job;
   Error error = json::readParams(jsonRequest.params, &job);
   if (error)
   {
      onError(error);
      return;
   }

   std::string requestUsername;
   error = json::readObject(job, "user", &requestUsername);
   if (error)
   {
      onError(error);
      return;
   }

   rstudio::spawner::impls::JobPtr pJob;
   error = rstudio::spawner::impls::Job::fromJson(job, &pJob);
   if (error)
   {
      onError(error);
      return;
   }

   if (!validateSpawnerRpcAuth(pConnection, username, requestUsername))
       return;

   rstudio::spawner::GetJobCompletionHandler onComplete = [=](const rstudio::spawner::impls::JobPtr& pJob)
   {
      if (!pJob)
      {
         onError(systemError(boost::system::errc::protocol_error, ERROR_LOCATION));
         return;
      }

      json::JsonRpcResponse response;
      response.setField("job", pJob->toJson());
      response.setResult(true);

      json::setJsonRpcResponse(response, &pConnection->response());
      pConnection->writeResponse();
   };

   error = spawnerClient()->submitJob(requestUsername, *pJob, onComplete, onError);
   if (error)
   {
      onError(error);
      return;
   }
}

void getJobState(const std::string& username,
                 boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   json::JsonRpcRequest jsonRequest;
   if (!validateRpcRequest(pConnection, &jsonRequest))
      return;

   http::ErrorHandler onError = boost::bind(onSpawnerRpcError, pConnection, _1);

   std::string requestUsername, jobId;
   Error error = json::readParams(jsonRequest.params, &requestUsername, &jobId);
   if (error)
   {
      onError(error);
      return;
   }

   if (!validateSpawnerRpcAuth(pConnection, username, requestUsername))
       return;

   auto onComplete = [=](const rstudio::spawner::impls::JobPtr& pJob)
   {
      if (!pJob)
      {
         onError(systemError(boost::system::errc::protocol_error, ERROR_LOCATION));
         return;
      }

      json::JsonRpcResponse response;
      response.setField("job", pJob->toJson());
      response.setResult(true);

      json::setJsonRpcResponse(response, &pConnection->response());
      pConnection->writeResponse();
   };

   error = spawnerClient()->getJobState(jobId, requestUsername, onComplete, onError);
   if (error)
   {
      onError(error);
      return;
   }
}

void controlJob(const std::string& username,
                boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   json::JsonRpcRequest jsonRequest;
   if (!validateRpcRequest(pConnection, &jsonRequest))
      return;

   http::ErrorHandler onError = boost::bind(onSpawnerRpcError, pConnection, _1);

   std::string requestUsername, jobId, operation;
   Error error = json::readParams(jsonRequest.params, &requestUsername, &jobId, &operation);
   if (error)
   {
      onError(error);
      return;
   }

   if (!validateSpawnerRpcAuth(pConnection, username, requestUsername))
       return;

   auto onComplete = [=](bool success)
   {
      json::JsonRpcResponse response;
      response.setResult(success);

      json::setJsonRpcResponse(response, &pConnection->response());
      pConnection->writeResponse();
   };

   error = spawnerClient()->commandJob(jobId, requestUsername, operation, onComplete, onError);
   if (error)
   {
      onError(error);
      return;
   }
}

void startJobStatusStream();

void stopJobStatusStream();

void startJobOutputStream();

void stopJobOutputStream();

void startJobResourceUtilizationStream();

void stopJobResourceUtilizationStream();

} // anonymous namespace

Error initialize()
{
   session_rpc::addHandler("/" kRpcSpawnerSessionBaseUri "/", boost::bind(&handleSessionRpc, _1, _2));
   session_rpc::addHandler("/spawner_rpc/kill_session", boost::bind(&killSession, _1, _2));
   session_rpc::addHandler("/spawner_rpc/get_sessions", boost::bind(&getSessions, _1, _2));
   session_rpc::addHandler("/spawner_rpc/get_info", boost::bind(&getSpawnerInfo, _1, _2));
   session_rpc::addHandler("/spawner_rpc/submit_job", boost::bind(&submitJob, _1, _2));
   session_rpc::addHandler("/spawner_rpc/get_job", boost::bind(&getJobState, _1, _2));
   session_rpc::addHandler("/spawner_rpc/control_job", boost::bind(&controlJob, _1, _2));

   return Success();
}

} // namespace rpc
} // namespace spawner
} // namespace server
} // namespace rstudio
