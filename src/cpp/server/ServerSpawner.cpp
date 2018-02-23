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

#include <core/http/Cookie.hpp>
#include <core/http/LocalStreamAsyncClient.hpp>
#include <core/http/SecureCookie.hpp>
#include <core/http/TcpIpAsyncClient.hpp>
#include <core/http/TcpIpAsyncClientSsl.hpp>
#include <core/json/JsonRpc.hpp>
#include <core/r_util/RVersionsPosix.hpp>
#include <core/SecureDictionary.hpp>
#include <core/SecureKeyFile.hpp>
#include <core/system/Crypto.hpp>
#include <core/system/FileMode.hpp>

#include <server/ServerOptionsOverlay.hpp>

#include <session/SessionConstants.hpp>

#include "load_balancer/LoadBalancer.hpp"
#include "ServerSpawner.hpp"

#define kPrivateKey "pk"

using namespace rstudio::core;
using namespace rstudio::core::system;

namespace rstudio {
namespace server {
namespace spawner {

namespace {

typedef boost::function<void(const std::vector<std::string>&)> GetJobNetworkCompletionHandler;
typedef boost::function<void(const std::string&)> GetSessionPortCompletionHandler;

std::string s_publicKey;
boost::shared_ptr<secure_dictionary::SecureDictionary> s_secureDict;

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

std::string createSpawnerAuthCookie(const std::string& username, const http::Request& request)
{
   http::Cookie authCookie =
         http::secure_cookie::createSecureCookie("user-id", username, request,
                                                 boost::posix_time::time_duration(1, 0, 0, 0),
                                                 "/", false);

   return authCookie.cookieHeaderValue();
}

boost::shared_ptr<http::IAsyncClient> spawnerClient(boost::asio::io_service& ioService)
{
   boost::shared_ptr<http::IAsyncClient> pClient;
   std::string addr = getServerStringOption(kSpawnerAddress);

   FilePath socketPath(addr);
   if (socketPath.exists())
   {
      // the address is a file - connect via unix domain socket
      pClient.reset(new http::LocalStreamAsyncClient(ioService, socketPath));
   }
   else
   {
      std::string port = getServerStringOption(kSpawnerPort);
      bool useSsl = getServerBoolOption(kSpawnerUseSsl);

      if (!useSsl)
         pClient.reset(new http::TcpIpAsyncClient(ioService, addr, port));
      else
         pClient.reset(new http::TcpIpAsyncClientSsl(ioService, addr, port, true));
   }

   return pClient;
}

void handleGetJobNetworkResponse(const http::Response& response,
                                 const GetJobNetworkCompletionHandler& onComplete)
{
   json::Value val;
   if (!json::parse(response.body(), &val))
   {
      LOG_ERROR_MESSAGE("Spawner job network endpoint returned invalid response: " +
                        response.statusMessage() + " " + response.body());
      onComplete(std::vector<std::string>());
      return;
   }

   if (val.type() != json::ObjectType)
   {
      LOG_ERROR_MESSAGE("Spawner job network endpoint returned invalid response: " +
                        response.statusMessage() + " " + response.body());
      onComplete(std::vector<std::string>());
      return;
   }

   const json::Object& responseJson = val.get_obj();

   auto iter = responseJson.find("ipAddresses");
   if (iter == responseJson.end())
   {
      LOG_ERROR_MESSAGE("Spawner job network endpoint returned invalid response: " +
                        response.statusMessage() + " " + response.body());
      onComplete(std::vector<std::string>());
      return;
   }

   const json::Value& ipVal = iter->second;
   if (ipVal.type() != json::ArrayType)
   {
      LOG_ERROR_MESSAGE("Spawner job network endpoint ipAddresses field is not an array: " +
                        json::write(ipVal));
      onComplete(std::vector<std::string>());
      return;
   }

   std::vector<std::string> ipAddresses;

   const json::Array& ipVals = ipVal.get_array();
   for (const json::Value& ipAddr : ipVals)
   {
      if (ipAddr.type() == json::StringType)
         ipAddresses.push_back(ipAddr.get_str());
   }

   // sort the IP addresses to ensure IPv4 comes first (prefer IPv4)
   std::sort(ipAddresses.begin(), ipAddresses.end(), [](const std::string& ip1, const std::string& ip2)
   {
      boost::system::error_code err;
      boost::asio::ip::address addr = boost::asio::ip::address::from_string(ip1, err);
      if (err)
         return false; // put invalid IPs at the back (shouldn't happen)

      boost::asio::ip::address addr2 = boost::asio::ip::address::from_string(ip2, err);
      if (err)
         return true; // put invalid IPs at the back

      if (addr.is_v4() && addr2.is_v6())
         return true;
      else if (addr.is_v6() && addr.is_v4())
         return false;
      else // they are both ipv4 or ipv6
         return ip1 < ip2;
   });

   onComplete(ipAddresses);
}

// gets IP addresses / host info for a running job
void getJobNetwork(boost::asio::io_service& ioService,
                   const std::string& jobId,
                   const std::string& username,
                   const GetJobNetworkCompletionHandler& onComplete,
                   const http::ErrorHandler& errorHandler)
{
   boost::shared_ptr<http::IAsyncClient> pClient = spawnerClient(ioService);

   std::string requestUri = "/v1/jobs/" + jobId + "/network";

   http::Request& req = pClient->request();
   req.setMethod("GET");
   req.setUri(requestUri);
   req.setHeader("Cookie", createSpawnerAuthCookie(username, req));

   pClient->execute(boost::bind(handleGetJobNetworkResponse, _1, onComplete), errorHandler);
}

void handleGetJobResponse(const http::Response& response,
                          const GetJobCompletionHandler& onComplete)
{
   json::Value val;
   if (!json::parse(response.body(), &val))
   {
      LOG_ERROR_MESSAGE("Spawner get job endpoint returned invalid response: " +
                        response.statusMessage() + " " + response.body());
      onComplete(rstudio::spawner::impls::JobPtr());
      return;
   }

   if (val.type() != json::ObjectType)
   {
      LOG_ERROR_MESSAGE("Spawner get job endpoint returned invalid response: " +
                        response.statusMessage() + " " + response.body());
      onComplete(rstudio::spawner::impls::JobPtr());
      return;
   }

   const json::Object& jobObj = val.get_obj();
   rstudio::spawner::impls::JobPtr job;

   Error error = rstudio::spawner::impls::Job::fromJson(jobObj, &job);
   if (error)
   {
      LOG_ERROR_MESSAGE("Spawner get job endpoint returned invalid job: " +
                        response.statusMessage() + " " + response.body());
      LOG_ERROR(error);
      onComplete(rstudio::spawner::impls::JobPtr());
      return;
   }

   onComplete(job);
}

void handleGetJobsResponse(const http::Response& response,
                           const GetJobsCompletionHandler& onComplete)
{
   json::Value val;
   if (!json::parse(response.body(), &val))
   {
      LOG_ERROR_MESSAGE("Spawner get jobs endpoint returned invalid response: " +
                        response.statusMessage() + " " + response.body());
      onComplete(std::vector<rstudio::spawner::impls::JobPtr>());
      return;
   }

   if (val.type() != json::ArrayType)
   {
      LOG_ERROR_MESSAGE("Spawner get jobs endpoint returned invalid response: " +
                        response.statusMessage() + " " + response.body());
      onComplete(std::vector<rstudio::spawner::impls::JobPtr>());
      return;
   }

   std::vector<rstudio::spawner::impls::JobPtr> jobs;

   const json::Array& jobsArray = val.get_array();
   for (const json::Value& jobVal : jobsArray)
   {
      if (jobVal.type() != json::ObjectType)
      {
         LOG_ERROR_MESSAGE("Spawner get jobs endpoint response contained invalid job " +
                           json::write(jobVal));
         continue;
      }

      const json::Object& jobObj = jobVal.get_obj();
      rstudio::spawner::impls::JobPtr job;

      Error error = rstudio::spawner::impls::Job::fromJson(jobObj, &job);
      if (error)
      {
         LOG_ERROR_MESSAGE("Spawner get jobs endpoint response contained invalid job " +
                           json::write(jobVal));
         LOG_ERROR(error);
         continue;
      }

      jobs.push_back(job);
   }

   onComplete(jobs);
}

void cleanupClient(boost::shared_ptr<http::IAsyncClient> pClient)
{
   pClient->close();
}

boost::regex s_portRegex("port ([\\d]+)");
void getSessionPort(boost::asio::io_service& ioService,
                    const std::string& jobId,
                    const std::string& username,
                    const GetSessionPortCompletionHandler& onComplete,
                    const http::ErrorHandler& errorHandler)
{
   boost::shared_ptr<http::IAsyncClient> pClient = spawnerClient(ioService);

   std::string requestUri = "/v1/jobs/" + jobId + "/output";

   http::Request& req = pClient->request();
   req.setMethod("GET");
   req.setUri(requestUri);
   req.setHeader("Cookie", createSpawnerAuthCookie(username, req));

   // create tracking variables on the heap so they can be accessed from the lambda
   boost::shared_ptr<std::string> pOutput(new std::string());
   boost::shared_ptr<bool> pComplete(new bool(false));

   pClient->execute(
    [=](const http::Response& response)
    {
       // if this response handler is called, we did not receive a chunked encoding response
       // this means that something went wrong, so log an error
       LOG_ERROR_MESSAGE("Output stream for job " + jobId + " returned non-chunked response: " +
                         response.statusMessage() + ": " + response.body());
       onComplete("");
    },
    [=](const Error& error)
    {
       // only consider this an error if we were unable to extract the port information
       if (!*pComplete)
          errorHandler(error);
    },
    [=](const http::Response& resp, const std::string& chunk) mutable
    {
       if (resp.statusCode() != http::status::Ok)
       {
         LOG_ERROR_MESSAGE("Output stream for job " + jobId + " returned invalid status: " +
                           resp.statusMessage());
         cleanupClient(pClient);
         onComplete("");
         return;
       }

       if (chunk.empty())
       {
          LOG_ERROR_MESSAGE("Output stream for job " + jobId + " completed, but did not contain a port");
          cleanupClient(pClient);
          onComplete("");
          return;
       }
       else
       {
          (*pOutput) += chunk;

          boost::smatch matches ;
          if (boost::regex_search(*pOutput, matches, s_portRegex))
          {
             std::string port = matches[1];

             *pComplete = true;
             cleanupClient(pClient);
             onComplete(port);
             return;
          }
       }
    });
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

void sendRequestToEndpoints(boost::asio::io_service& ioService,
                            const boost::shared_ptr<SessionEndpoints>& pEndpoints,
                            const boost::shared_ptr<http::Request>& pRequest,
                            const std::string& username,
                            const std::string& jobId,
                            const http::ResponseHandler& onResponse,
                            const http::ErrorHandler& onError)
{
   if (pEndpoints->size() == 0)
   {
      onError(systemError(boost::system::errc::connection_refused, ERROR_LOCATION));
      return;
   }

   SessionEndpoint endpoint = pEndpoints->back();
   pEndpoints->pop_back();

   // create async client
   boost::shared_ptr<http::IAsyncClient> pClient(
            new http::TcpIpAsyncClient(ioService, endpoint.first, endpoint.second));

   pClient->request().assign(*pRequest);

   pClient->execute(onResponse,
    [&ioService, pEndpoints, pRequest, username, jobId, onResponse, onError] (const Error& error)
    {
       // keep trying all other endpoints
       sendRequestToEndpoints(ioService, pEndpoints, pRequest, username, jobId, onResponse, onError);
    });
}

} // anonymous namespace

Error launchSession(boost::asio::io_service& ioService,
                    r_util::SessionLaunchProfile profile,
                    const std::vector<std::string>& args,
                    const http::Request& request,
                    const http::ResponseHandler& responseHandler,
                    const http::ErrorHandler& errorHandler)
{
   boost::shared_ptr<http::IAsyncClient> pClient = spawnerClient(ioService);

   // add the public key to the launcher executable environment
   // this will be forwarded to rsession when it is launched, which will allow it
   // to verify incoming connections/messages to ensure they are from rserver and are on
   // behalf of the user that actually owns the session
   profile.config.environment.push_back(std::make_pair(kRStudioSigningKey, s_publicKey));

   // write the profile to a string, which will be written to the launcher process via stdin
   std::string profileStr = json::write(r_util::sessionLaunchProfileToJson(profile));

   std::string project = http::util::urlEncode(profile.context.scope.projectId().asString());
   std::string sessionIdentifier = project + profile.context.scope.id();

   // set up job
   rstudio::spawner::impls::Job job;
   job.name = "Session " + sessionIdentifier;
   job.tags = {sessionIdentifier, project};
   job.user = profile.context.username;
   job.exe = getServerStringOption(kLauncherPath);
   job.args = args;
   job.stdin = profileStr;
   job.cluster = getServerStringOption(kSpawnerDefaultCluster);

   // set special r versions path env var so multiple r versions can be resolved
   job.environment.push_back(std::make_pair(kRStudioRVersionsPath,
                                            server::getServerPathOption(kRVersionsPath).absolutePath()));

   // set up spawner http request
   http::Request& req = pClient->request();
   req.setMethod("POST");
   req.setUri("/v1/jobs");
   req.setBody(json::write(job.toJson()));
   req.setHeader("Cookie", createSpawnerAuthCookie(profile.context.username, request));

   // launch the session
   pClient->execute(responseHandler, errorHandler);
   return Success();
}

void getSessionEndpoints(boost::asio::io_service& ioService,
                         const std::string& sessionIdentifier,
                         const std::string& username,
                         const GetSessionEndpointsCompletionHandler& onComplete,
                         const http::ErrorHandler& errorHandler)
{
   using namespace rstudio::spawner::impls;

   std::vector<std::string> tags { sessionIdentifier };

   // get all jobs associated with the session
   getJobsWithTags(ioService, tags, username,
    [&ioService, onComplete, errorHandler, sessionIdentifier, username](const std::vector<JobPtr>& jobs)
    {
       std::vector<JobPtr> jobCopies = jobs;

       if (jobCopies.size() == 0)
       {
          // no jobs found for the session
          onComplete(SessionEndpoints());
          return;
       }

       // get the latest job
       std::sort(jobCopies.begin(), jobCopies.end(),
        [](const JobPtr& pLeft, const JobPtr& pRight) -> bool
        {
           return pLeft->submissionTime < pRight->submissionTime;
        });
       const JobPtr& pJob = jobCopies.front();

       // get the network information (IP address) for the session's job
       getJobSessionEndpoints(ioService, pJob->id, username, onComplete, errorHandler);

    }, errorHandler);
}

void getJobSessionEndpoints(boost::asio::io_service& ioService,
                            const std::string& jobId,
                            const std::string& username,
                            const GetSessionEndpointsCompletionHandler& onComplete,
                            const http::ErrorHandler& errorHandler)
{
   using namespace rstudio::spawner::impls;

   getJobNetwork(ioService, jobId, username,
    [jobId, &ioService, onComplete, username, errorHandler](const std::vector<std::string>& ipAddresses)
    {
       if (ipAddresses.size() == 0)
       {
          LOG_ERROR_MESSAGE("Job spawner returned no IP addresses for job id " + jobId);
          onComplete(SessionEndpoints());
          return;
       }

       // get the port that the session has bound to
       getSessionPort(ioService, jobId, username,
       [=](const std::string& port)
       {
          if (port.empty())
          {
             LOG_ERROR_MESSAGE("Job spawner returned no port for job id " + jobId);
             onComplete(SessionEndpoints());
             return;
          }

          SessionEndpoints endpoints;
          for (const std::string& ipAddress : ipAddresses)
          {
             endpoints.push_back(std::make_pair(ipAddress, port));
          }

          onComplete(endpoints);
       }, errorHandler);
    }, errorHandler);
}

void getJobState(boost::asio::io_service& ioService,
                 const std::string& username,
                 const std::string& jobId,
                 const GetJobCompletionHandler& onComplete,
                 const http::ErrorHandler& errorHandler)
{
   boost::shared_ptr<http::IAsyncClient> pClient = spawnerClient(ioService);

   std::string requestUri = "/v1/jobs/" + jobId;

   http::Request& req = pClient->request();
   req.setMethod("GET");
   req.setUri(requestUri);
   req.setHeader("Cookie", createSpawnerAuthCookie(username, req));

   pClient->execute(boost::bind(handleGetJobResponse, _1, onComplete), errorHandler);
}

void getJobsWithTags(boost::asio::io_service& ioService,
                     const std::vector<std::string>& tags,
                     const std::string& username,
                     const GetJobsCompletionHandler& onComplete,
                     const http::ErrorHandler& errorHandler)
{
   boost::shared_ptr<http::IAsyncClient> pClient = spawnerClient(ioService);

   std::string requestUri = "/v1/jobs?status=Running&";
   for (const std::string& tag : tags)
   {
      requestUri += "tag=" + tag + "&";
   }

   // strip off trailing &
   boost::trim_right_if(requestUri, boost::is_any_of("&"));

   http::Request& req = pClient->request();
   req.setMethod("GET");
   req.setUri(requestUri);
   req.setHeader("Cookie", createSpawnerAuthCookie(username, req));

   pClient->execute(boost::bind(handleGetJobsResponse, _1, onComplete), errorHandler);
}

Error sendJobSessionRequest(boost::asio::io_service& ioService,
                            const http::Request& request,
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

   getJobSessionEndpoints(ioService, jobId, username,
    [&ioService, username, onResponse, onError, pRequest, jobId](const SessionEndpoints& endpoints)
    {
       boost::shared_ptr<SessionEndpoints> pEndpoints(new SessionEndpoints(endpoints));
       sendRequestToEndpoints(ioService, pEndpoints, pRequest, username, jobId, onResponse, onError);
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
   request.setHeader(kRStudioMessageSignature, signatureHeader);
   return Success();
}

Error initialize()
{
   using namespace core::system;

   // do not initialize if the spawner has not been set up in config
   if (getServerStringOption(kSpawnerAddress).empty())
      return Success();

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
         "user read/write permissions (to protect it's contents). "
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

} // namespace spawner
} // namespace server
} // namespace rstudio
