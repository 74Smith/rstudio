/*
 * ServerSpawner.cpp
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

#include <boost/algorithm/string.hpp>

#include <core/http/AsyncServer.hpp>
#include <core/http/Cookie.hpp>
#include <core/http/LocalStreamAsyncClient.hpp>
#include <server_core/http/SecureCookie.hpp>
#include <core/http/TcpIpAsyncClient.hpp>
#include <core/http/TcpIpAsyncClientSsl.hpp>
#include <core/json/JsonRpc.hpp>
#include <core/r_util/RVersionsPosix.hpp>
#include <server_core/SecureDictionary.hpp>
#include <server_core/SecureKeyFile.hpp>
#include <server_core/SocketRpc.hpp>
#include <core/system/Crypto.hpp>
#include <core/system/FileMode.hpp>

#include <server/ServerObject.hpp>
#include <server/ServerOptions.hpp>
#include <server/ServerOptionsOverlay.hpp>
#include <server/ServerSessionProxy.hpp>

#include <session/SessionConstants.hpp>

#include <impls/Job.hpp>

#include "load_balancer/LoadBalancer.hpp"
#include "ServerSessionRpc.hpp"

#include "ServerSpawner.hpp"

#define kPrivateKey "pk"
#define kRpcSpawnerSessionBaseUri "spawner_session_rpc"

using namespace rstudio::core;
using namespace rstudio::core::system;

namespace rstudio {
namespace server {
namespace spawner {

namespace {

// cache variables
typedef std::map<std::string, rstudio::spawner::SessionEndpoint> EndpointCache;
typedef std::queue<std::string> KeyQueue;
EndpointCache s_endpointCache;
KeyQueue s_keyQueue;
boost::mutex s_mutex;

// key variables
std::string s_publicKey;
boost::shared_ptr<secure_dictionary::SecureDictionary> s_secureDict;

// client variable
boost::shared_ptr<rstudio::spawner::SpawnerClient> s_spawnerClient;

Error keyFileNotFoundError(const FilePath& keyFile)
{
   return systemError(
      boost::system::errc::no_such_file_or_directory,
      "The RSA key file " + keyFile.absolutePath() + " must be "
      "provided for all servers defined as load-balancer nodes and the keys must match. "
      "Create the private RSA key file by generating an openssl RSA key, "
      "then extract its public key and ensure "
      "that the private key is owned by root with 0600 permissions. "
      "This can be accomplished with the following commands: "
      "sudo openssl genpkey -algorithm RSA -out /etc/rstudio/spawner.pem -pkeyopt rsa_keygen_bits:2048 && "
      "sudo openssl rsa -in /etc/rstudio/spawner.pem -pubout > /etc/rstudio/spawner.pub && "
      "sudo chmod 0600 /etc/rstudio/spawner.pem",
      ERROR_LOCATION);
}

std::string getPrivateKey()
{
   return s_secureDict->get(kPrivateKey);
}

Error generateKeyFiles(const FilePath& publicKeyPath,
                       const FilePath& privateKeyPath)
{
   Error error = core::system::crypto::generateRsaKeyFiles(publicKeyPath, privateKeyPath);
   if (error)
      return error;

   // change modes so public key is readable by all
   error = changeFileMode(publicKeyPath, core::system::UserReadWriteGroupEveryoneReadMode);
   if (error)
      return error;

   // change mode so private key is only readable by user
   error = changeFileMode(privateKeyPath, core::system::UserReadWriteMode);
   if (error)
      return error;

   return Success();
}

Error loadSpawnerKeys()
{
   // validate that the rsa public/private keys exist
   FilePath privateKey("/etc/rstudio/spawner.pem");
   FilePath publicKey("/etc/rstudio/spawner.pub");

   // if we are in load balancing mode and the keys are not generated
   // return an error as the admin needs to set up the keys across nodes
   bool missingKey = !(privateKey.exists() && publicKey.exists());
   if (load_balancer::isLoadBalanced() && missingKey)
      return keyFileNotFoundError(privateKey);

   // otherwise generate them automatically if they do not exist
   if (missingKey)
   {
      Error error = generateKeyFiles(publicKey, privateKey);
      if (error)
         return error;
   }

   // ensure the private key is only user-readable
   FileMode fileMode = UserReadWriteGroupEveryoneReadMode;
   Error error = getFileMode(privateKey, &fileMode);
   if (error && (error.code() != boost::system::errc::not_supported))
      return error;

   if (fileMode != UserReadWriteMode)
   {
      return systemError(
         boost::system::errc::permission_denied,
         "The config file " + privateKey.absolutePath() + " must have "
         "user read/write permissions (to protect its contents). "
         "Please change its permissions to user read/write as "
         "follows: sudo chmod 0600 " + privateKey.absolutePath(),
         ERROR_LOCATION);
   }

   error = key_file::readSecureKeyFile(publicKey.absolutePath(), &s_publicKey);
   if (error)
      return error;

   std::string privateKeyStr;
   error = key_file::readSecureKeyFile(privateKey.absolutePath(), &privateKeyStr);
   if (error)
      return error;

   // protect the private key by putting it into a secure dictionary
   s_secureDict.reset(new secure_dictionary::SecureDictionary());
   s_secureDict->allocate();
   s_secureDict->set(kPrivateKey, privateKeyStr);

   return Success();
}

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
   s_spawnerClient->sendRequestToEndpoints(
            boost::make_shared<rstudio::spawner::SessionEndpoints>(endpoints),
            pSignedRequest, onResponse, onError);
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
          s_spawnerClient->getSessionEndpoints(
                   sessionId, requestUsername,
                   boost::bind(forwardRpcToSession, pConnection, _1, rpcMethod, requestUsername, onResponse, onError),
                   onError);
       });
   }
   else
   {
      s_spawnerClient->getSessionEndpoints(
               sessionId, requestUsername,
               boost::bind(forwardRpcToSession, pConnection, _1,rpcMethod, requestUsername, onResponse, onError),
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
   s_spawnerClient->getSessionJob(sessionId, requestUsername,
    [=](const rstudio::spawner::impls::JobPtr& pJob)
    {
       if (pJob)
       {
          s_spawnerClient->commandJob(pJob->id, requestUsername,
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
}

void getSessions(const std::string& username,
                 boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   http::Response& response = pConnection->response();

   json::JsonRpcRequest jsonRequest;
   if (!validateRpcRequest(pConnection, &jsonRequest))
      return;

   // read request params
   std::string status;
   std::string requestUsername;
   Error error = json::readParams(jsonRequest.params, &status, &requestUsername);
   if (error)
   {
      json::setJsonRpcError(error, &response);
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

   if (requestUsername == "*")
   {
      // a * indicates to get all jobs for all users
      // in that case, fetch jobs as the server user since
      // he should be an admin (and has access to all jobs)
      requestUsername = options().serverUser();
   }

   s_spawnerClient->getJobs(status, {}, requestUsername,
    [=](const std::vector<rstudio::spawner::impls::JobPtr>& jobs)
    {
       json::Array jobsArray;
       for (const rstudio::spawner::impls::JobPtr& pJob : jobs)
       {
          // only report the job if it's a session
          if (pJob->name.find("Session") == 0)
            jobsArray.push_back(pJob->toJson());
       }

       onComplete(jobsArray);
    }, onError);
}

} // anonymous namespace

Error launchSession(r_util::SessionLaunchProfile profile,
                    const std::vector<std::string>& args,
                    const http::Request& request,
                    const http::ResponseHandler& responseHandler,
                    const http::ErrorHandler& errorHandler)
{
   // add the public key to the launcher executable environment
   // this will be forwarded to rsession when it is launched, which will allow it
   // to verify incoming connections/messages to ensure they are from rserver and are on
   // behalf of the user that actually owns the session
   profile.config.environment.push_back(std::make_pair(kRStudioSigningKey, s_publicKey));

   // remove rpc key as we want to keep it secret from users (use the auth cookie instead)
   core::system::unsetenv(&profile.config.environment, kServerRpcSecretEnvVar);

   // create an auth cookie for use by the spawner session to pass back
   // to us for authorization of RPCs - we create this cookie with an absurdly long expiration
   // because it is only applicable to the spawner session and users should always be able
   // to continue to log in to their session
   http::Cookie authCookie =
         http::secure_cookie::createSecureCookie("user-id", profile.context.username,
                                                 http::Request(),
                                                  boost::posix_time::time_duration(24 * 365, 0, 0, 0),
                                                  "/", false);
   profile.config.environment.push_back(std::make_pair(kRstudioRpcCookieEnvVar,
                                        authCookie.cookieHeaderValue()));

   // write the profile to a string, which will be written to the launcher process via stdin
   std::string profileStr = json::write(r_util::sessionLaunchProfileToJson(profile));

   std::string project = http::util::urlEncode(profile.context.scope.projectId().asString());
   std::string shortSessionId = profile.context.scope.id();
   std::string sessionIdentifier = project + profile.context.scope.id();

   // set up job
   rstudio::spawner::impls::Job job;
   job.name = "Session " + sessionIdentifier;
   job.tags = {sessionIdentifier, project, shortSessionId};
   job.user = profile.context.username;
   job.exe = getServerStringOption(kLauncherPath);
   job.args = args;
   job.stdin = profileStr;
   job.cluster = getServerStringOption(kSpawnerDefaultCluster);

   // set special r versions path env var so multiple r versions can be resolved in rserver-launcher
   job.environment.push_back(std::make_pair(kRStudioRVersionsPath,
                             server::getServerPathOption(kRVersionsPath).absolutePath()));

   spawnerClient()->submitJob(profile.context.username, job, responseHandler, errorHandler);
   return Success();
}

Error sendJobSessionRequest(const http::Request& request,
                            const std::string& username,
                            const std::string& jobId,
                            const http::ResponseHandler& onResponse,
                            const http::ErrorHandler& onError)
{
   boost::shared_ptr<http::Request> pRequest(new http::Request());
   pRequest->assign(request);
   pRequest->setHeader(kRStudioUserIdentityDisplay, username);

   Error error = signRequest(*pRequest);
   if (error)
      return error;

   spawnerClient()->getJobSessionEndpoints(jobId, username,
    [=](const rstudio::spawner::SessionEndpoints& endpoints)
    {
       boost::shared_ptr<rstudio::spawner::SessionEndpoints> pEndpoints(
                new rstudio::spawner::SessionEndpoints(endpoints));
       spawnerClient()->sendRequestToEndpoints(pEndpoints, pRequest, onResponse, onError);
    }, onError);

   return Success();
}

Error signRequest(http::Request& request)
{
   // get request username - this MUST be set
   std::string username = request.headerValue(kRStudioUserIdentityDisplay);
   if (username.empty())
      return systemError(boost::system::errc::permission_denied, "No user specified", ERROR_LOCATION);

   // get request date - stamp our own if it is not present
   // including the date in message signatures prevents replay attacks
   std::string date = request.headerValue("Date");
   if (date.empty())
   {
      date = http::util::httpDate();
      request.setHeader("Date", date);
   }

   std::string payload = username + "\n" + date + "\n" + request.body();

   // calculate message signature
   std::string signature;
   Error error = crypto::rsaSign(payload, getPrivateKey(), &signature);
   if (error)
      return error;

   // base-64 encode the signature so it can be put on the HTTP request
   std::vector<unsigned char> signatureData;
   std::copy(signature.begin(), signature.end(), std::back_inserter(signatureData));

   std::string signatureHeader;
   error = crypto::base64Encode(signatureData, &signatureHeader);
   if (error)
      return error;

   // stamp signature on the reuqest
   request.setHeader(kRstudioMessageSignature, signatureHeader);
   return Success();
}

boost::shared_ptr<rstudio::spawner::SpawnerClient> spawnerClient()
{
   return s_spawnerClient;
}

bool getCachedSessionEndpoint(const std::string& sessionId,
                              const std::string& username,
                              rstudio::spawner::SessionEndpoint* pOutEndpoint)
{
   EndpointCache::iterator iter;
   LOCK_MUTEX(s_mutex)
   {
     iter = s_endpointCache.find(sessionId + "." + username);
     if (iter == s_endpointCache.end())
        return false;
   }
   END_LOCK_MUTEX

   *pOutEndpoint = iter->second;
   return true;
}

void cacheSessionEndpoint(const std::string& sessionId,
                          const std::string& username,
                          const rstudio::spawner::SessionEndpoint& endpoint)
{
   LOCK_MUTEX(s_mutex)
   {
      if (s_endpointCache.size() >= 1000)
      {
         // the cache has reached maximum size
         // remove the oldest key from the cache
         std::string expiredKey = s_keyQueue.front();
         s_keyQueue.pop();

         s_endpointCache.erase(expiredKey);
      }

      s_endpointCache[sessionId + "." + username] = endpoint;
   }
   END_LOCK_MUTEX
}

Error initialize()
{
   using namespace core::system;

   // do not initialize if the spawner has not been set up in config
   if (getServerStringOption(kSpawnerAddress).empty())
      return Success();

   if (getServerBoolOption(kSpawnerSessionsEnabled))
   {
      // load Spawner RSA keys
      // this is only needed when spawner sessions are in use
      // so session executables can verify signatures for integrity verification
      Error error = loadSpawnerKeys();
      if (error)
         return error;

      session_rpc::addHandler("/" kRpcSpawnerSessionBaseUri "/", boost::bind(&handleSessionRpc, _1, _2));
      session_rpc::addHandler("/spawner_rpc/kill_session", boost::bind(&killSession, _1, _2));
      session_rpc::addHandler("/spawner_rpc/get_sessions", boost::bind(&getSessions, _1, _2));
   }

   // initialize global client used by other server modules
   const std::string& port = getServerStringOption(kSpawnerPort);
   if (port.empty())
   {
      s_spawnerClient.reset(
               new rstudio::spawner::SpawnerClient(server::server()->ioService(),
                                                   getServerStringOption(kSpawnerAddress)));
   }
   else
   {
      s_spawnerClient.reset(
               new rstudio::spawner::SpawnerClient(server::server()->ioService(),
                                                   getServerStringOption(kSpawnerAddress),
                                                   port,
                                                   getServerBoolOption(kSpawnerUseSsl)));
   }

   return s_spawnerClient->initialize();
}

} // namespace spawner
} // namespace server
} // namespace rstudio
