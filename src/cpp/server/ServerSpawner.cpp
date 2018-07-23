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
#include <core/collection/LruCache.hpp>
#include <core/http/AsyncServer.hpp>
#include <core/http/Cookie.hpp>
#include <core/http/LocalStreamAsyncClient.hpp>
#include <core/http/TcpIpAsyncClient.hpp>
#include <core/http/TcpIpAsyncClientSsl.hpp>
#include <core/http/Util.hpp>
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
#include <server/ServerUriHandlers.hpp>
#include <server/launcher/LauncherConstants.hpp>

#include <session/SessionConstants.hpp>
#include <session/SessionOptionsOverlay.hpp>
#include <session/projects/SessionProjectSharing.hpp>

#include <impls/Job.hpp>

#include "load_balancer/LoadBalancer.hpp"
#include "ServerActivation.hpp"
#include "ServerSpawner.hpp"
#include "ServerSpawnerRpc.hpp"
#include "ServerSpawnerParams.hpp"

#define kPrivateKey                "pk"
#define kSpawnerMountsFile         "/etc/rstudio/spawner-mounts"
#define kSpawnerEnvFile            "/etc/rstudio/spawner-env"
#define kSpawnerPortsFile          "/etc/rstudio/spawner-ports"

using namespace rstudio::core;
using namespace rstudio::core::system;

namespace rstudio {
namespace server {
namespace spawner {

namespace {

// endpoint cache
collection::LruCache<std::string, rstudio::spawner::SessionEndpoint> s_endpointCache(1000);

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

void applyEnvironment(rstudio::spawner::impls::Job* pJob,
                      core::system::Options* pOptions)
{
   for (const core::system::Option& env : s_environment)
   {
      core::system::Option copy = env;
      boost::replace_all(copy.second, "{USER}", pJob->user);

      // stamp the environment on both the job and the rsession profile
      // this will make the env var available to both the container and the session process
      pJob->environment.push_back(copy);
      pOptions->push_back(copy);
   }
}

void applyExposedPorts(rstudio::spawner::impls::Job* pJob)
{
   // apply hard-coded ports first - these MUST always be present in a containerized session
   pJob->exposedPorts.emplace_back(safe_convert::stringTo<int>(kContainerSessionDefaultPort, 8788));
   pJob->exposedPorts.emplace_back(safe_convert::stringTo<int>(kSessionProxyDefaultPort, 8789));

   // apply user-defined exposed ports
   for (const rstudio::spawner::impls::ExposedPort& port : s_ports)
   {
      pJob->exposedPorts.push_back(port);
   }
}

bool spawnerEnabled()
{
   return activation::spawnerEnabled();
}

bool spawnerSessionsEnabled()
{
   return getServerBoolOption(kSpawnerSessionsEnabled);
}

void launcherHandler(const http::Request& request, http::Response* pResponse)
{
   FilePath wwwPath(options().getOverlayOption(kLauncherWwwPath));
   pResponse->setCacheableFile(
         wwwPath.complete(http::util::pathAfterPrefix(request, "/launcher/")),
         request);
}

void replaceArg(const std::string& argName,
                const std::string& argValue,
                std::vector<std::string>* pArgs)
{
   for (size_t i = 0; i < pArgs->size(); ++i)
   {
      if (pArgs->at(i) == argName)
      {
         // extra safe bounds checking
         if (i + 1 < pArgs->size())
            (*pArgs)[i+1] = argValue;

         return;
      }
   }
}

Error getIsContainerSession(const LaunchParameters& launchParams,
                            const std::string& username,
                            const boost::function<void(bool)>& onSuccess,
                            const http::ErrorHandler& onError)
{
   if (!launchParams.containerImage().empty())
   {
      onSuccess(true);
      return Success();
   }

   if (getServerStringOption(kSpawnerSessionsContainerImage).empty())
   {
      // we only will say the session should use containers if we have a default container image to use
      // otherwise, it is unknown whether or not containers should have been used - this should
      // have come from the UI launchParams, but since it didn't that means that the user didn't fill it out
      // or the UI was bypassed entirely - in this case, we respect the server option
      onSuccess(false);
      return Success();
   }

   // container not explicitly specified and possibly should use containers if we can
   // need to query the cluster to determine if containers are permissible
   return spawnerClient()->getCluster(launchParams.cluster(), username,
    [=](const json::Object& cluster) mutable
    {
       if (cluster.empty())
       {
          onError(systemError(boost::system::errc::protocol_error,
                              "Cluster " + launchParams.cluster() + " not found",
                              ERROR_LOCATION));
          return;
       }

       bool supportsContainers;
       Error error = json::getOptionalParam(cluster, "supportsContainers", false, &supportsContainers);
       if (error)
       {
          onError(error);
          return;
       }


       onSuccess(supportsContainers);

    }, onError);
}

void removeCachedSessionLaunchParams(const std::string& sessionId,
                                     const std::string& username)
{
   std::string key = sessionId + "." + username;

   FilePath sharedStoragePath = getServerPathOption(kSharedStoragePath);
   FilePath cacheDir = sharedStoragePath.complete("launch-params");
   FilePath cacheFile = cacheDir.childPath(key);

   Error error = cacheFile.removeIfExists();
   if (error)
   {
      LOG_ERROR(error);
   }
}

bool getCachedSessionLaunchParams(const std::string& sessionId,
                                  const std::string& username,
                                  LaunchParameters* pOutParams)
{
   std::string key = sessionId + "." + username;

   FilePath sharedStoragePath = getServerPathOption(kSharedStoragePath);
   FilePath cacheDir = sharedStoragePath.complete("launch-params");
   FilePath cacheFile = cacheDir.childPath(key);

   std::string launchParamsStr;
   Error error = readStringFromFile(cacheFile, &launchParamsStr);
   if (error)
   {
      LOG_ERROR(error);
      return false;
   }

   json::Value jsonVal;
   if (!json::parse(launchParamsStr, &jsonVal))
   {
      LOG_ERROR(systemError(json::errc::ParseError, ERROR_LOCATION));
      removeCachedSessionLaunchParams(sessionId, username);
      return false;
   }

   if (jsonVal.type() != json::ObjectType)
   {
      LOG_ERROR(systemError(json::errc::ParseError, ERROR_LOCATION));
      removeCachedSessionLaunchParams(sessionId, username);
      return false;
   }

   error = LaunchParameters::fromJson(jsonVal.get_obj(), pOutParams);
   if (error)
   {
      LOG_ERROR(error);
      removeCachedSessionLaunchParams(sessionId, username);
      return false;
   }

   return true;
}

void cacheSessionLaunchParams(const std::string& sessionId,
                              const std::string& username,
                              const LaunchParameters& params)
{
   std::string key = sessionId + "." + username;

   FilePath sharedStoragePath = getServerPathOption(kSharedStoragePath);
   FilePath cacheDir = sharedStoragePath.complete("launch-params");

   Error error = cacheDir.ensureDirectory();
   if (error)
   {
      LOG_ERROR(error);
      return;
   }

   FilePath cacheFile = cacheDir.childPath(key);
   json::Object paramsObj = params.toJson();
   std::string jsonStr = json::write(paramsObj);

   // note: writing to the file is not synchronized in any way
   // because the cache is only written to when a user has interacted with a particular session
   // via the UI and that should not happen concurrently. even if it did, the contents of the
   // file most likely fit within a single block so a garbage write should not even occur
   error = writeStringToFile(cacheFile, jsonStr);
   if (error)
   {
      LOG_ERROR(error);
   }
}

void pruneLaunchParamCacheEntries(const boost::shared_ptr<std::vector<FilePath> >& pEntries,
                                  const boost::function<void(void)>& onComplete)
{
   if (pEntries->empty())
   {
      onComplete();
      return;
   }

   const FilePath& filePath = pEntries->front();
   size_t pos = filePath.filename().find(".");
   if (pos == std::string::npos || pos >= filePath.filename().size())
   {
      // invalid filename - should be [sessionId.user]
      // skip this file
      pEntries->erase(pEntries->begin());
      pruneLaunchParamCacheEntries(pEntries, onComplete);
   }

   std::string sessionId = filePath.filename().substr(0, pos);
   std::string username = filePath.filename().substr(pos + 1);

   spawnerClient()->getSessionJob(sessionId, username, true,
    [=](const rstudio::spawner::impls::JobPtr& pJob)
    {
       if (!pJob || pJob->status == rstudio::spawner::impls::Job::Status::Killed)
       {
          // session is no longer running and is safe to clear from the cache
          removeCachedSessionLaunchParams(sessionId, username);
       }

       // keep checking to see if the other entries need pruning
       pEntries->erase(pEntries->begin());
       pruneLaunchParamCacheEntries(pEntries, onComplete);
    },
    [=](const Error& error)
    {
       LOG_ERROR(error);

       // keep trying to prune the other entries - this might have been a transient failure
       pEntries->erase(pEntries->begin());
       pruneLaunchParamCacheEntries(pEntries, onComplete);
    });
}

void onPruneLaunchParamsCacheTimer(const boost::system::error_code& ec,
                                   const boost::shared_ptr<boost::asio::deadline_timer>& pTimer,
                                   const boost::function<void(void)>& onComplete)
{
   if (ec == boost::asio::error::operation_aborted)
      return;

   FilePath sharedStoragePath = getServerPathOption(kSharedStoragePath);
   FilePath cacheDir = sharedStoragePath.complete("launch-params");

   boost::shared_ptr<std::vector<FilePath> > pChildren = boost::make_shared<std::vector<FilePath> >();
   Error error = cacheDir.children(pChildren.get());
   if (error)
   {
      LOG_ERROR(error);
      return;
   }

   pruneLaunchParamCacheEntries(pChildren, onComplete);
}

void startLaunchParamsCachePruneTimer()
{
   boost::shared_ptr<boost::asio::deadline_timer> pTimer =
         boost::make_shared<boost::asio::deadline_timer>(server::server()->ioService());

   pTimer->expires_from_now(boost::posix_time::minutes(30));
   pTimer->async_wait(boost::bind(onPruneLaunchParamsCacheTimer,
                                  boost::asio::placeholders::error,
                                  pTimer,
                                  startLaunchParamsCachePruneTimer));
}

} // anonymous namespace

void getSpawnerSessions(const std::string& username,
                        const std::vector<std::string>& fields,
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

   std::vector<std::string> fieldsCopy = fields;
   if (!fieldsCopy.empty())
   {
      // include the tag in the fields list because we have to check to see if
      // the job is a session - only do this if no fields are specified as empty
      // fields set returns all fields on the job
      fieldsCopy.push_back("tags");
   }

   Error error = s_spawnerClient->getJobs(fieldsCopy, statuses, {}, requestUsername,
    [=](const std::vector<rstudio::spawner::impls::JobPtr>& jobs)
    {
       json::Array jobsArray;
       for (const rstudio::spawner::impls::JobPtr& pJob : jobs)
       {
          // only report the job if it's a session
          auto it = std::find(pJob->tags.begin(), pJob->tags.end(), kLauncherRSessionTag);
          if (it != pJob->tags.end())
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

Error getIsContainerSession(const std::string& sessionId,
                            const std::string& username,
                            const boost::function<void (bool)>& onSuccess,
                            const http::ErrorHandler& onError)
{
   return spawnerClient()->getSessionJob(sessionId, username, true,
    [=](const rstudio::spawner::impls::JobPtr& pJob)
    {
       if (!pJob)
       {
          onError(systemError(boost::system::errc::protocol_error,
                              "Session " + sessionId + " does not exist",
                              ERROR_LOCATION));
          return;
       }

       onSuccess(pJob->container && !pJob->container.get().image.empty());

    }, onError);
}

Error launchSession(r_util::SessionLaunchProfile profile,
                    const std::vector<std::string>& args,
                    const http::Request& request,
                    const http::ResponseHandler& responseHandler,
                    const http::ErrorHandler& errorHandler)
{
   std::string project = http::util::urlEncode(profile.context.scope.projectId().asString());
   std::string shortSessionId = profile.context.scope.id();
   std::string sessionIdentifier = project + profile.context.scope.id();

   // create defaults for launch parameters
   LaunchParameters launchParams;

   // extract any launch parameters from the request
   json::JsonRpcRequest req;
   Error error = json::parseJsonRpcRequest(request.body(), &req);
   if (!error)
   {
      // no error checking here since we'll just use defaults for missing values
      json::Value jsonParams;
      auto paramIter = req.kwparams.find("launch_parameters");
      if (paramIter != req.kwparams.end() &&
          paramIter->second.type() == json::ObjectType)
      {
         error = LaunchParameters::fromJson(paramIter->second.get_obj(), &launchParams);
         if (error)
            LOG_ERROR(error);

         // cache launch params for later use by this sessio
         cacheSessionLaunchParams(shortSessionId, profile.context.username, launchParams);
      }
      else
      {
         // launch params were not specified - attempt to use the cached launch params for the session
         // this is necessary in cases like project switching where we need to recreate the session
         // as it was before instead of using (possibly) nonsensical defaults
         if (!getCachedSessionLaunchParams(shortSessionId, profile.context.username, &launchParams))
         {
            // there were no cached launch params for this session -
            // return an error as we cannot assume what launch configuration the user intended
            return Error(json::errc::ParamMissing, ERROR_LOCATION);
         }
      }
   }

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
   // get user details
   core::system::user::User user;
   error = core::system::user::userFromUsername(profile.context.username, &user);
   if (error)
      return error;

   // determine if this session is containerized
   return getIsContainerSession(launchParams, profile.context.username,
    [=](bool isContainerSession) mutable
    {
      // create default job name; we embed a lot of metadata here to make it easy to find the job on
      // the back-end (the user-facing job name is stored in a tag)
      std::string name("Session " + sessionIdentifier + " (" + profile.context.username + ")");
      if (!launchParams.name().empty()) 
         name += " - " + launchParams.name();

      // set up job
      rstudio::spawner::impls::Job job;
      job.name = name;
      job.tags = {sessionIdentifier, project, shortSessionId, kLauncherRSessionTag,
         kLauncherRSessionNameTag ":" + launchParams.name()};
      job.user = profile.context.username;
      job.exe = getServerStringOption(kLauncherPath);
      job.args = args;

       // set up job
       rstudio::spawner::impls::Job job;
       job.name = "Session " + sessionIdentifier;
       job.tags = {sessionIdentifier, project, shortSessionId};
       job.user = profile.context.username;
       job.exe = getServerStringOption(kLauncherPath);
       job.args = args;

       // modify rserver-launcher args depending on whether the job is containerized or not
       bool disabledProjectSharing = false;
       if (isContainerSession)
       {
          // enable stderr logging since containers have an ephemeral syslog
          job.args.push_back("--log-stderr");

          if (getServerBoolOption(kSpawnerSessionsCreateContainerUser))
          {
             // create user within the container
             std::string uid = safe_convert::numberToString(user.userId);
             std::string gid = safe_convert::numberToString(user.groupId);

             job.args.push_back("--" kLauncherCreateContainerUser);
             job.args.push_back("1");

             job.args.push_back("--" kLauncherContainerUserUid);
             job.args.push_back(uid);

             job.args.push_back("--" kLauncherContainerGroupGid);
             job.args.push_back(gid);
          }

          // disable project sharing (if enabled)
          // project sharing not yet supported for containerized sessions
          if (getServerBoolOption(kServerProjectSharing))
          {
             disabledProjectSharing = true;
             replaceArg("--" kServerProjectSharing, "0", &job.args);
             profile.config.environment.push_back({kRStudioDisableProjectSharing, "1"});

             LOG_WARNING_MESSAGE("Project sharing is currently not supported when running containerized "
                                 "sessions. It has automatically been disabled for session " +
                                 sessionIdentifier);
          }
       }
       else
       {
          if (getServerStringOption(kSpawnerSessionsCallbackAddress).empty() &&
              getServerBoolOption(kServerProjectSharing))
          {
             disabledProjectSharing = true;
             replaceArg("--" kServerProjectSharing, "0", &job.args);
             profile.config.environment.push_back({kRStudioDisableProjectSharing, "1"});

             LOG_WARNING_MESSAGE(std::string(kSpawnerSessionsCallbackAddress) +
                                 "must be set when using spawner sessions. This should be set "
                                 " to a reachable address that rserver is running on from any spawner node. "
                                 " Disabling project sharing for session " + sessionIdentifier);
          }
       }

       // copy user-specified parameters
       job.cluster = launchParams.cluster();

       // set limits and constraints if defined (otherwise leave undefined)
       if (!launchParams.constraints().empty())
          job.placementConstraints = launchParams.constraints();
       if (!launchParams.limits().empty())
          job.resourceLimits = launchParams.limits();

       if (isContainerSession)
       {
          std::string containerImage = launchParams.containerImage();

          // build container information
          rstudio::spawner::impls::Container container;

          if (!containerImage.empty())
             container.image = containerImage;

          bool runContainerAsRoot = getServerBoolOption(kSpawnerSessionsContainerRunAsRoot);
          bool createContainerUser = getServerBoolOption(kSpawnerSessionsCreateContainerUser);

          if (!runContainerAsRoot && !createContainerUser)
          {
             // only start as non-root user if we were told not to run as root
             // and that we should not create the container user
             // if creating the container user, we need root privilege to do so
             container.runAsUserId = user.userId;
             container.runAsGroupId = user.groupId;
          }

          job.container = container;

          applyMounts(&job);
          applyEnvironment(&job, &profile.config.environment);
          applyExposedPorts(&job);

          // the rsession process needs to bind to a port explicitly instead of choosing a port
          // when running in an isolated container
          profile.config.args.push_back({"--" kWwwPortSessionOption, kContainerSessionDefaultPort});

          // turn on session proxy so random port traffic (such as shiny apps) work correctly
          profile.config.args.push_back({"--" kSessionProxyEnabled, "1"});
          profile.config.args.push_back({"--" kSessionProxyPort, kSessionProxyDefaultPort});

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
          if (!disabledProjectSharing)
          {
             profile.config.args.push_back({"--" kRServerAddress,
                                           options().getOverlayOption(kSpawnerSessionsCallbackAddress)});
             profile.config.args.push_back({"--" kRServerTcpPort, options().wwwPort()});
          }

          // tell rsession to bind on a random port
          profile.config.args.push_back({"--" kWwwPortSessionOption, "0"});

          // bind session proxy to random port (since port space is likely shared)
          profile.config.args.push_back({"--" kSessionProxyEnabled, "1"});
          profile.config.args.push_back({"--" kSessionProxyPort, "0"});
       }

       // write the profile to a string, which will be written to the launcher process via stdin
       std::string profileStr = json::write(r_util::sessionLaunchProfileToJson(profile));
       job.stdin = profileStr;

       // set special r versions path env var so multiple r versions can be resolved in rserver-launcher
       job.environment.push_back(std::make_pair(kRStudioRVersionsPath,
                                 server::getServerPathOption(kRVersionsPath).absolutePath()));

       error = spawnerClient()->submitJob(profile.context.username, job, responseHandler, errorHandler);
    }, errorHandler);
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
   std::string key = sessionId + "." + username;
   return s_endpointCache.get(key, pOutEndpoint);
}

void cacheSessionEndpoint(const std::string& sessionId,
                          const std::string& username,
                          const rstudio::spawner::SessionEndpoint& endpoint)
{
   std::string key = sessionId + "." + username;
   s_endpointCache.insert(key, endpoint);
}

Error initialize()
{
   using namespace core::system;

   // do not initialize if the spawner has not been set up in config
   if (getServerStringOption(kSpawnerAddress).empty())
      return Success();

   // start timer to continuously prune old launch params cache entries
   startLaunchParamsCachePruneTimer();

   // add handler for launcher UI
   uri_handlers::addBlocking("/launcher", launcherHandler);

   if (spawnerSessionsEnabled())
   {
      // load Spawner RSA keys
      // this is only needed when spawner sessions are in use
      // so session executables can verify signatures for integrity verification
      Error error = loadSpawnerKeys();
      if (error)
         return error;

      // container configuration files
      error = parseSpawnerMountsFile();
      if (error)
         return error;

      error = parseSpawnerEnvironmentFile();
      if (error)
         return error;

      error = parseSpawnerPortsFile();
      if (error)
         return error;
   }

   // initialize spawner rpc
   // we always do this if the spawner information is available,
   // regardless of whether or not spawner sessions are enabled
   // (we might want to allow access to spawner jobs without spawner sessions, for example)
   Error error = rpc::initialize();
   if (error)
      return error;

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
