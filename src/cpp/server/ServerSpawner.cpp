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

#include <core/FileSerializer.hpp>
#include <core/http/AsyncServer.hpp>
#include <core/http/Cookie.hpp>
#include <core/http/LocalStreamAsyncClient.hpp>
#include <core/http/TcpIpAsyncClient.hpp>
#include <core/http/TcpIpAsyncClientSsl.hpp>
#include <core/json/JsonRpc.hpp>
#include <core/r_util/RVersionsPosix.hpp>
#include <core/system/Crypto.hpp>
#include <core/system/Environment.hpp>
#include <core/system/FileMode.hpp>
#include <core/text/DcfParser.hpp>

#include <server_core/http/SecureCookie.hpp>
#include <server_core/SecureDictionary.hpp>
#include <server_core/SecureKeyFile.hpp>
#include <server_core/sessions/SessionSignature.hpp>
#include <server_core/SocketRpc.hpp>

#include <server/ServerObject.hpp>
#include <server/ServerOptions.hpp>
#include <server/ServerOptionsOverlay.hpp>
#include <server/ServerSessionProxy.hpp>
#include <server/launcher/LauncherConstants.hpp>

#include <session/SessionConstants.hpp>
#include <session/SessionOptionsOverlay.hpp>

#include <impls/Job.hpp>

#include "load_balancer/LoadBalancer.hpp"
#include "ServerSessionRpc.hpp"

#include "ServerSpawner.hpp"

#define kPrivateKey                "pk"
#define kRpcSpawnerSessionBaseUri  "spawner_session_rpc"
#define kSpawnerMountsFile         "/etc/rstudio/spawner-mounts"
#define kSpawnerEnvFile            "/etc/rstudio/spawner-env"
#define kSpawnerPortsFile          "/etc/rstudio/spawner-ports"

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

// spawner collections (for containers)
std::vector<rstudio::spawner::impls::Mount> s_mounts;
core::system::Options s_environment;
typedef std::vector<rstudio::spawner::impls::ExposedPort> ExposedPorts;
ExposedPorts s_ports;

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

Error parseSpawnerMount(const std::string& spawnerMount,
                        rstudio::spawner::impls::Mount* pMount)
{
   using namespace rstudio::spawner::impls;

   std::map<std::string, std::string> fields;
   std::string err;

   Error error = text::parseDcfFile(spawnerMount, true, &fields, &err);
   if (error)
      return error;

   std::string path = string_utils::trimWhitespace(fields["Path"]);
   std::string mountPath = string_utils::trimWhitespace(fields["MountPath"]);
   std::string host = string_utils::trimWhitespace(fields["Host"]);
   bool readOnly = (boost::iequals(string_utils::trimWhitespace(fields["ReadOnly"]), "true"));

   if (path.empty())
   {
      return systemError(boost::system::errc::protocol_error,
                         "Path must be specified to indicate where the data source lives",
                         ERROR_LOCATION);
   }

   if (mountPath.empty())
   {
      return systemError(boost::system::errc::protocol_error,
                         "MountPath must be specified to indicate where the data should be mounted to",
                         ERROR_LOCATION);
   }

   pMount->mountPath = mountPath;
   pMount->readOnly = readOnly;

   if (host.empty())
   {
      // host mount
      pMount->mount = HostMount(path);
   }
   else
   {
      // nfs mount
      pMount->mount = NfsMount(host, path);
   }

   return Success();
}

Error parseSpawnerMountsFile()
{
   using namespace rstudio::spawner::impls;

   std::string contents;
   FilePath mountsFile(kSpawnerMountsFile);

   Error error = readStringFromFile(mountsFile, &contents);
   if (error)
      return error;

   // split the file contents by two newlines
   // each entry will be treated as its own dcf file
   size_t pos = 0;
   while (pos < contents.size() - 1)
   {
      size_t lastFoundPos = contents.find("\n\n", pos);
      if (lastFoundPos == std::string::npos)
         lastFoundPos = contents.size() - 1;

      std::string mountEntry = contents.substr(pos, lastFoundPos - pos);

      // check if the lines are all comments or whitespace
      // if so, then we will skip this entry
      bool skipEntry = true;
      std::vector<std::string> mountEntryLines;
      boost::algorithm::split(mountEntryLines, mountEntry, boost::is_any_of("\n"));
      BOOST_FOREACH(const std::string& line, mountEntryLines)
      {
         std::string trimmedLine = string_utils::trimWhitespace(line);

         // check if line is a comment or purely whitespace
         if (trimmedLine.empty() || (trimmedLine.size() > 0 && trimmedLine.at(0) == '#'))
            continue;

         skipEntry = false;
         break;
      }

      if (!skipEntry)
      {
         Mount mount;
         Error error = parseSpawnerMount(mountEntry, &mount);

         if (error)
            return error;

         s_mounts.push_back(mount);
      }

      pos = lastFoundPos + 2;
   }

   return Success();
}

class MountTransformVisitor : public boost::static_visitor<void>
{
public:
   MountTransformVisitor(const std::string& user) : user_(user) {}

   void operator()(rstudio::spawner::impls::HostMount& mount) const
   {
      return transform(mount.path);
   }

   void operator()(rstudio::spawner::impls::NfsMount& mount) const
   {
      return transform(mount.path);
   }

   void transform(std::string& path) const
   {
      // replace all special variables with the correct value
      boost::replace_all(path, "{USER}", user_);
   }

private:
   std::string user_;
};

void applyMounts(rstudio::spawner::impls::Job* pJob)
{
   for (const rstudio::spawner::impls::Mount& mount : s_mounts)
   {
      rstudio::spawner::impls::Mount copy = mount;
      boost::replace_all(copy.mountPath, "{USER}", pJob->user);

      MountTransformVisitor visitor(pJob->user);
      boost::apply_visitor(visitor, copy.mount);

      pJob->mounts.push_back(copy);
   }
}

Error parseSpawnerEnvironmentFile()
{
   FilePath envFile(kSpawnerEnvFile);

   // environment variable overrides are not required
   if (!envFile.exists())
      return Success();

   Error error = readCollectionFromFile<core::system::Options>(envFile, &s_environment,
    [=](const std::string& line, core::system::Option* pPair)
    {
       // filter out comments
       if (boost::starts_with(line, "#"))
          return ReadCollectionIgnoreLine;

       size_t pos = line.find('=');
       if (pos == std::string::npos)
          return ReadCollectionIgnoreLine;

       pPair->first = line.substr(0, pos);
       pPair->second = line.substr(pos+1);

       return ReadCollectionAddLine ;
    });

   return error;
}

Error parseSpawnerPortsFile()
{
   FilePath portsFile(kSpawnerPortsFile);

   // additional port forwards are not required
   if (!portsFile.exists())
      return Success();

   Error error = readCollectionFromFile<ExposedPorts>(portsFile, &s_ports,
    [=](const std::string& line, rstudio::spawner::impls::ExposedPort* pPort)
    {
       // filter out comments
       if (boost::starts_with(line, "#"))
          return ReadCollectionIgnoreLine;

       int portNumber = safe_convert::stringTo(line, 0);
       if (portNumber == 0)
          return ReadCollectionIgnoreLine;

       pPort->targetPort = portNumber;
       return ReadCollectionAddLine ;
    });

   return error;
}

void applyEnvironment(rstudio::spawner::impls::Job* pJob)
{
   for (const core::system::Option& env : s_environment)
   {
      core::system::Option copy = env;
      boost::replace_all(copy.second, "{USER}", pJob->user);

      pJob->environment.push_back(copy);
   }
}

void applyExposedPorts(rstudio::spawner::impls::Job* pJob)
{
   // apply hard-coded ports first - these MUST always be present in a containerized session
   pJob->exposedPorts.emplace_back(safe_convert::stringTo<int>(kContainerSessionDefaultPort, 8788));
   pJob->exposedPorts.emplace_back(safe_convert::stringTo<int>(kContainerTerminalDefaultPort, 8789));

   // apply user-defined exposed ports
   for (const rstudio::spawner::impls::ExposedPort& port : s_ports)
   {
      pJob->exposedPorts.push_back(port);
   }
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
   error = s_spawnerClient->getSessionJob(sessionId, requestUsername,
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

} // anonymous namespace

void getSpawnerSessions(const std::string& username,
                        const std::vector<std::string>& statuses,
                        const boost::function<void(const json::Array&)>& onComplete,
                        const http::ErrorHandler& onError)
{
   std::string requestUsername = username;

   if (requestUsername == "*")
   {
      // a * indicates to get all jobs for all users
      // in that case, fetch jobs as the server user since
      // he should be an admin (and has access to all jobs)
      requestUsername = options().serverUser();
   }

   Error error = s_spawnerClient->getJobs(statuses, {}, username,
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

   if (error)
   {
      onError(error);
      return;
   }
}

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
   job.cluster = getServerStringOption(kSpawnerDefaultCluster);

   std::string containerImage = getServerStringOption(kSpawnerSessionsContainerImage);
   if (!containerImage.empty())
   {
      // build container information
      rstudio::spawner::impls::Container container;
      container.image = containerImage;

      bool runContainerAsRoot = getServerBoolOption(kSpawnerSessionsContainerRunAsRoot);
      bool createContainerUser = getServerBoolOption(kSpawnerSessionsCreateContainerUser);

      if (!runContainerAsRoot && !createContainerUser)
      {
         // only start as non-root user if we were told not to run as root
         // and that we should not create the container user
         // if creating the container user, we need root privilege to do so
         core::system::user::User user;
         Error error = core::system::user::userFromUsername(job.user, &user);
         if (error)
            return error;

         container.runAsUserId = user.userId;
         container.runAsGroupId = user.groupId;
      }

      job.container = container;

      applyMounts(&job);
      applyEnvironment(&job);
      applyExposedPorts(&job);

      // the rsession process needs to bind to a port explicitly instead of choosing a port
      // when running in an isolated container
      profile.config.args.push_back({"--" kWwwPortSessionOption, kContainerSessionDefaultPort});

      // in containers, we want to bind the terminal websocket port specifically
      // instead of binding to a random port (so we can port-forward it properly)
      profile.config.args.push_back({"--" kTerminalPortOption, kContainerTerminalDefaultPort});

      if (runContainerAsRoot)
      {
         // if running as root, ensure the minimum user ID is set to 0
         core::system::setenv(&profile.config.environment, "RSTUDIO_MINIMUM_USER_ID", "0");
      }
   }
   else
   {
      // not using containers
      // callback address for sessions to communicate back to rserver over tcp
      profile.config.args.push_back({"--" kRServerAddress,
                                     options().getOverlayOption(kSpawnerSessionsCallbackAddress)});
      profile.config.args.push_back({"--" kRServerTcpPort, options().wwwPort()});

      // tell rsession to bind on a random port
      profile.config.args.push_back({"--" kWwwPortSessionOption, "0"});
   }

   // write the profile to a string, which will be written to the launcher process via stdin
   std::string profileStr = json::write(r_util::sessionLaunchProfileToJson(profile));
   job.stdin = profileStr;

   // set special r versions path env var so multiple r versions can be resolved in rserver-launcher
   job.environment.push_back(std::make_pair(kRStudioRVersionsPath,
                             server::getServerPathOption(kRVersionsPath).absolutePath()));

   Error error = spawnerClient()->submitJob(profile.context.username, job, responseHandler, errorHandler);
   return error;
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

   error = spawnerClient()->getJobSessionEndpoints(jobId, username,
    [=](const rstudio::spawner::SessionEndpoints& endpoints)
    {
       boost::shared_ptr<rstudio::spawner::SessionEndpoints> pEndpoints(
                new rstudio::spawner::SessionEndpoints(endpoints));
       spawnerClient()->sendRequestToEndpoints(pEndpoints, pRequest, onResponse, onError);
    }, onError);

   return error;
}

Error signRequest(http::Request& request)
{
   return server_core::sessions::signRequest(getPrivateKey(), request);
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

      std::string key = sessionId + "." + username;
      s_keyQueue.push(key);
      s_endpointCache[key] = endpoint;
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

   if (!getServerStringOption(kSpawnerSessionsContainerImage).empty())
   {
      // using containerized spawner sessions
      Error error = parseSpawnerMountsFile();
      if (error)
         return error;

      error = parseSpawnerEnvironmentFile();
      if (error)
         return error;

      error = parseSpawnerPortsFile();
      if (error)
         return error;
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
