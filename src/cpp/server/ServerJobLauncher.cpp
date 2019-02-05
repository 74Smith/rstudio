/*
 * ServerJobLauncher.cpp
 *
 * Copyright (C) 2018-19 by RStudio, Inc.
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

#include "ServerJobLauncher.hpp"

#include <boost/algorithm/string.hpp>

#include <core/collection/LruCache.hpp>
#include <core/ExponentialBackoff.hpp>
#include <core/FileLock.hpp>
#include <core/FileSerializer.hpp>
#include <core/http/AsyncServer.hpp>
#include <core/http/Cookie.hpp>
#include <core/http/LocalStreamAsyncClient.hpp>
#include <core/http/TcpIpAsyncClient.hpp>
#include <core/http/TcpIpAsyncClientSsl.hpp>
#include <core/json/RapidJsonRpc.hpp>
#include <core/r_util/RVersionsPosix.hpp>
#include <core/r_util/RActiveSessions.hpp>
#include <core/system/Crypto.hpp>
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
#include <session/SessionRoute.hpp>

#include "load_balancer/LoadBalancer.hpp"
#include "ServerActivation.hpp"
#include "ServerJobLauncherRpc.hpp"
#include "ServerJobLauncherParams.hpp"
#include "ServerSessionRpc.hpp"

#define kPrivateKey                "pk"
#define kLauncherMountsFile        "/etc/rstudio/launcher-mounts"
#define kLauncherEnvFile           "/etc/rstudio/launcher-env"
#define kLauncherPortsFile         "/etc/rstudio/launcher-ports"
#define kLauncherAdhocEnvFile      "/etc/rstudio/launcher-adhoc-env"
#define kLauncherAdhocPortsFile    "/etc/rstudio/launcher-adhoc-ports"

using namespace rstudio::core;
using namespace rstudio::core::system;
namespace json = rapid_json;

namespace rstudio {
namespace server {
namespace job_launcher {

namespace {

// endpoint cache
collection::LruCache<std::string, rstudio::job_launcher::client::SessionEndpoint> s_endpointCache(1000);

// key variables
std::string s_publicKey;
boost::shared_ptr<secure_dictionary::SecureDictionary> s_secureDict;

// client variable
boost::shared_ptr<rstudio::job_launcher::client::LauncherClient> s_launcherClient;

// mounts to apply to container jobs
std::vector<std::pair<JobTypeScope, rstudio::job_launcher::impls::Mount>> s_mounts;

// environment variables to apply to container jobs (one set for session jobs, another for ad-hoc jobs)
core::system::Options s_sessionEnvironment;
core::system::Options s_adhocEnvironment;

// ports to open for container jobs (one set for session jobs, another for ad-hoc jobs)
typedef std::vector<rstudio::job_launcher::impls::ExposedPort> ExposedPorts;
ExposedPorts s_sessionPorts;
ExposedPorts s_adhocPorts;

Error parseJobTypeString(const std::string& jobType, JobTypeScope defaultType, JobTypeScope* pScope)
{
   std::string jobTypeLower = string_utils::toLower(jobType);
   if (jobTypeLower.empty())
      *pScope = defaultType;
   else if (jobTypeLower == "any")
      *pScope = JobTypeScope::ANY;
   else if (jobTypeLower == "adhoc")
      *pScope = JobTypeScope::ADHOC;
   else if (jobTypeLower == "session")
      *pScope = JobTypeScope::SESSION;
   else
      return systemError(boost::system::errc::protocol_error,
                         "JobType must be one of 'any', 'adhoc', or 'session'",
                         ERROR_LOCATION);
   return Success();
}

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
      "sudo openssl genpkey -algorithm RSA -out /etc/rstudio/launcher.pem -pkeyopt rsa_keygen_bits:2048 && "
      "sudo openssl rsa -in /etc/rstudio/launcher.pem -pubout > /etc/rstudio/launcher.pub && "
      "sudo chmod 0600 /etc/rstudio/launcher.pem",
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

Error loadLauncherKeys()
{
   // validate that the rsa public/private keys exist
   FilePath privateKey("/etc/rstudio/launcher.pem");
   FilePath publicKey("/etc/rstudio/launcher.pub");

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

   error = key_file::readSecureKeyFile(publicKey, &s_publicKey);
   if (error)
      return error;

   std::string privateKeyStr;
   error = key_file::readSecureKeyFile(privateKey, &privateKeyStr);
   if (error)
      return error;

   // protect the private key by putting it into a secure dictionary
   s_secureDict.reset(new secure_dictionary::SecureDictionary());
   s_secureDict->allocate();
   s_secureDict->set(kPrivateKey, privateKeyStr);

   return Success();
}

Error parseLauncherMount(const std::string& launcherMount,
                         JobTypeScope* pScope,
                         rstudio::job_launcher::impls::Mount* pMount)
{
   using namespace rstudio::job_launcher::impls;

   std::map<std::string, std::string> fields;
   std::string err;

   Error error = text::parseDcfFile(launcherMount, true, &fields, &err);
   if (error)
      return error;

   std::string path = string_utils::trimWhitespace(fields["Path"]);
   std::string mountPath = string_utils::trimWhitespace(fields["MountPath"]);
   std::string host = string_utils::trimWhitespace(fields["Host"]);
   bool readOnly = (boost::iequals(string_utils::trimWhitespace(fields["ReadOnly"]), "true"));
   std::string jobType = string_utils::trimWhitespace(fields["JobType"]);
   error = parseJobTypeString(jobType, JobTypeScope::SESSION, pScope);
   if (error)
      return error;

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

Error parseLauncherMountsFile()
{
   using namespace rstudio::job_launcher::impls;

   std::string contents;
   FilePath mountsFile(kLauncherMountsFile);

   // mounts are not required - if not found just skip
   if (!mountsFile.exists())
      return Success();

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
         JobTypeScope scope;
         Mount mount;
         Error error = parseLauncherMount(mountEntry, &scope, &mount);

         if (error)
            return error;

         s_mounts.push_back(std::make_pair(scope, mount));
      }

      pos = lastFoundPos + 2;
   }

   return Success();
}

class MountTransformVisitor : public boost::static_visitor<void>
{
public:
   MountTransformVisitor(const std::string& user) : user_(user) {}

   void operator()(rstudio::job_launcher::impls::HostMount& mount) const
   {
      return transform(mount.path);
   }

   void operator()(rstudio::job_launcher::impls::NfsMount& mount) const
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

Error parseLauncherEnvironmentFile(const FilePath& envFile, core::system::Options* pOptions)
{
   // environment variable overrides are not required
   if (!envFile.exists())
      return Success();

   Error error = readCollectionFromFile<core::system::Options>(envFile, pOptions,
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

       return ReadCollectionAddLine;
    });

   return error;
}

Error parseLauncherEnvironmentFiles()
{
   FilePath envFile(kLauncherEnvFile);
   Error error = parseLauncherEnvironmentFile(envFile, &s_sessionEnvironment);
   if (error)
      return error;

   FilePath adhocEnvFile(kLauncherAdhocEnvFile);
   return parseLauncherEnvironmentFile(adhocEnvFile, &s_adhocEnvironment);
}

Error parseLauncherPortsFile(const FilePath& portsFile, ExposedPorts* pPorts)
{
   // additional port forwards are not required
   if (!portsFile.exists())
      return Success();

   Error error = readCollectionFromFile<ExposedPorts>(portsFile, pPorts,
    [=](const std::string& line, rstudio::job_launcher::impls::ExposedPort* pPort)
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

Error parseLauncherPortsFiles()
{
   FilePath portsFile(kLauncherPortsFile);
   Error error = parseLauncherPortsFile(portsFile, &s_sessionPorts);
   if (error)
      return error;

   FilePath adhocPortsFile(kLauncherAdhocPortsFile);
   return parseLauncherPortsFile(adhocPortsFile, &s_adhocPorts);
}

void launcherHandler(const http::Request& request, http::Response* pResponse)
{
   FilePath wwwPath(options().getOverlayOption(kLauncherWwwPath));

   // force revalidation on shipped files (so new copies are served after upgrade)
   pResponse->setCacheWithRevalidationHeaders();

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

   if (getServerStringOption(kLauncherSessionsContainerImage).empty())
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
   return launcherClient()->getCluster(launchParams.cluster(), username,
    [=](const rapid_json::Object& cluster) mutable
    {
       bool supportsContainers;
       Error error = rapid_json::getOptionalParam(cluster, "supportsContainers", false, &supportsContainers);
       if (error)
       {
          onError(error);
          return;
       }

       onSuccess(supportsContainers);
    }, onError);
}

void getJobsFeatureAvailableRpcHandler(const std::string& username,
                    boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   rapid_json::JsonRpcRequest jsonRequest;
   if (!rpc::validateRpcRequest(pConnection, &jsonRequest))
      return;
   rapid_json::setJsonRpcResult(
         job_launcher::launcherJobsEnabled(job_launcher::JobsEnabledCheck::CHECK_ALL),
         &pConnection->response());
   pConnection->writeResponse();
}

void ensureServerUserIsLauncherAdmin()
{
   auto getUserInfo = [](ExponentialBackoffPtr pBackoff)
   {
      auto stopServer = []()
      {
         LOG_WARNING_MESSAGE("Stopping server...");

         Error error = core::system::killProcess(::getpid(), SIGTERM);
         if (error)
            LOG_ERROR(error);
      };

      launcherClient()->getUser(options().serverUser(),
       [=](const rapid_json::Object& user)
       {
          bool isAdmin;
          Error error = rapid_json::readObject(user,
                                               "isAdmin", &isAdmin);
          if (error)
          {
             LOG_ERROR(error);
             LOG_ERROR_MESSAGE("Unable to determine if server user is a Job Launcher admin - "
                               "please ensure that the rserver.conf server-user's group matches the "
                               "Job Launcher admin-group parameter");
             stopServer();
             return;
          }

          if (!isAdmin)
          {
             LOG_ERROR_MESSAGE("server-user is not a Job Launcher admin - "
                               "you must ensure that the rserver.conf server-user's group matches the "
                               "Job Launcher admin-group parameter in order to correctly use the launcher");
             stopServer();
          }
       },
       [=](const Error& error)
       {
          LOG_ERROR(error);

          // keep trying
          bool keepTrying = pBackoff->next();
          if (!keepTrying)
          {
             // we have tried to determine if the server user is a launcher admin
             // but we are continuously failing to connect - stop the server as this
             // is an unrecoverable error condition
             LOG_ERROR_MESSAGE("Could not get user information from Job Launcher");
             stopServer();
          }
       });
   };

   ExponentialBackoffPtr exponentialBackoff =
         boost::make_shared<ExponentialBackoff>(server::server()->ioService(),
                                                boost::posix_time::milliseconds(500),
                                                boost::posix_time::milliseconds(5000),
                                                25, // approximately 2 minutes
                                                getUserInfo);
   exponentialBackoff->next();
}

void transformMount(
      const std::string& user,
      rstudio::job_launcher::impls::Mount* pMount)
{
   boost::replace_all(pMount->mountPath, "{USER}", user);

   MountTransformVisitor visitor(user);
   boost::apply_visitor(visitor, pMount->mount);
}

void transformEnvVar(
      const std::string& user,
      core::system::Option* pEnv)
{
   boost::replace_all(pEnv->second, "{USER}", user);
}

} // anonymous namespace

void getLauncherSessions(const std::string& username,
                         const std::vector<std::string>& fields,
                         const std::vector<std::string>& statuses,
                         const boost::function<void(const rapid_json::Array&)>& onComplete,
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

   Error error = launcherClient()->getJobs(fieldsCopy, statuses, {}, requestUsername,
    [=](const std::vector<rstudio::job_launcher::impls::JobPtr>& jobs)
    {
       rapid_json::Array jobsArray;
       for (const rstudio::job_launcher::impls::JobPtr& pJob : jobs)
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
   return launcherClient()->getSessionJob(sessionId, username, true,
    [=](const rstudio::job_launcher::impls::JobPtr& pJob)
    {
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
   rapid_json::JsonRpcRequest req;
   Error error = rapid_json::parseJsonRpcRequest(request.body(), &req);
   if (!error)
   {
      // no error checking here since we'll just use defaults for missing values
      rapid_json::Value jsonParams;
      auto paramIter = req.kwparams.find("launch_parameters");
      if (paramIter != req.kwparams.end() &&
          (*paramIter).value().type() == rapid_json::ObjectType)
      {
         error = LaunchParameters::fromJson((*paramIter).value().get_obj(), &launchParams);
         if (error)
            LOG_ERROR(error);
      }
      else
      {
         // launch params were not specified - return an error as we cannot assume
         // what launch configuration the user intended
         return Error(core::json::errc::LaunchParametersMissing, ERROR_LOCATION);
      }
   }

   // add the public key to the launcher executable environment
   // this will be forwarded to rsession when it is launched, which will allow it
   // to verify incoming connections/messages to ensure they are from rserver and are on
   // behalf of the user that actually owns the session
   profile.config.environment.push_back({kRStudioSigningKey, s_publicKey});

   // remove rpc key as we want to keep it secret from users (use the auth cookie instead)
   core::system::unsetenv(&profile.config.environment, kServerRpcSecretEnvVar);

   // create an auth cookie for use by the job launcher session to pass back
   // to us for authorization of RPCs - we create this cookie with an absurdly long expiration
   // because it is only applicable to the job launcher session and users should always be able
   // to continue to log in to their session
   http::Cookie authCookie =
         http::secure_cookie::createSecureCookie("user-id", profile.context.username,
                                                 http::Request(),
                                                  boost::posix_time::time_duration(24 * 365, 0, 0, 0),
                                                  "/", false);
   profile.config.environment.push_back({kRstudioRpcCookieEnvVar, authCookie.cookieHeaderValue()});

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
       rstudio::job_launcher::impls::Job job;
       job.name = name;
       job.tags = {sessionIdentifier, project, shortSessionId, kLauncherRSessionTag,
                   kLauncherRSessionNameTag ":" + launchParams.name(), kSessionIdTag ":" + sessionIdentifier};
       job.user = profile.context.username;
       job.exe = getServerStringOption(kLauncherPath);
       job.args = args;

       // modify rserver-launcher args depending on whether the job is containerized or not
       bool callbackAddressDisabled = getServerStringOption(kLauncherSessionsCallbackAddress).empty();
       if (isContainerSession)
       {
          // enable stderr logging since containers have an ephemeral syslog
          job.args.push_back("--log-stderr");

          if (getServerBoolOption(kLauncherSessionsCreateContainerUser))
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
             replaceArg("--" kServerProjectSharing, "0", &job.args);
             profile.config.environment.push_back({kRStudioDisableProjectSharing, "1"});

             LOG_WARNING_MESSAGE("Project sharing is currently not supported when running containerized "
                                 "sessions. It has automatically been disabled for session " +
                                 sessionIdentifier);
          }
       }
       else
       {
          if (callbackAddressDisabled && getServerBoolOption(kServerProjectSharing))
          {
             replaceArg("--" kServerProjectSharing, "0", &job.args);
             profile.config.environment.push_back({kRStudioDisableProjectSharing, "1"});

             LOG_WARNING_MESSAGE(std::string(kLauncherSessionsCallbackAddress) +
                                 " must be set when using launcher sessions with project sharing. This should be set "
                                 " to a reachable address that rserver is running on from any launcher session node. "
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
          rstudio::job_launcher::impls::Container container;

          if (!containerImage.empty())
             container.image = containerImage;

          bool runContainerAsRoot = getServerBoolOption(kLauncherSessionsContainerRunAsRoot);
          bool createContainerUser = getServerBoolOption(kLauncherSessionsCreateContainerUser);

          if (!runContainerAsRoot && !createContainerUser)
          {
             // only start as non-root user if we were told not to run as root
             // and that we should not create the container user
             // if creating the container user, we need root privilege to do so
             container.runAsUserId = user.userId;
             container.runAsGroupId = user.groupId;
          }

          job.container = container;

          applyConfiguredMounts(JobTypeScope::SESSION, &job);
          applyConfiguredEnvironment(JobTypeScope::SESSION, &job, &profile.config.environment);
          applyConfiguredExposedPorts(JobTypeScope::SESSION, &job);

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

          // tell rsession to bind on a random port
          profile.config.args.push_back({"--" kWwwPortSessionOption, "0"});

          // bind session proxy to random port (since port space is likely shared)
          profile.config.args.push_back({"--" kSessionProxyEnabled, "1"});
          profile.config.args.push_back({"--" kSessionProxyPort, "0"});
       }

       // callback address for sessions to communicate back to rserver over tcp;
       if (!callbackAddressDisabled)
       {
          profile.config.args.push_back({"--" kRServerAddress,
                                        options().getOverlayOption(kLauncherSessionsCallbackAddress)});
          profile.config.args.push_back({"--" kRServerTcpPort, options().wwwPort()});
       }

       // set file locking to distributed mode - this is necessary for the session fie locks
       // to play nicely in a distributed manner
       // (it is important for the session to not treat pids as reliable indicators
       // of liveness of OTHER sessions - see LinkBasedFileLock)
       core::system::setenv(&profile.config.environment,
                            kRStudioDistributedLockingEnabled,
                            "1");

       // write the profile to a string, which will be written to the launcher process via stdin
       std::string profileStr = core::json::write(r_util::sessionLaunchProfileToJson(profile));
       job.stdin = profileStr;

       // set special r versions path env var so multiple r versions can be resolved in rserver-launcher
       job.environment.push_back(std::make_pair(kRStudioRVersionsPath,
                                    server::getServerPathOption(kRVersionsPath).absolutePath()));

       // set auth minimum user id - needed by session project initialization in rserver-launcher
       // to properly obfuscate user id
       job.environment.push_back(std::make_pair(kRStudioMinimumUserId,
                                    safe_convert::numberToString(options().authMinimumUserId())));

       error = launcherClient()->submitJob(profile.context.username, job, responseHandler, errorHandler);
    }, errorHandler);
}

Error getSessionIdFromJob(const rstudio::job_launcher::impls::JobPtr& pJob, std::string* pSessionId)
{
   // get the session id from the job tags
   std::vector<std::string>::const_iterator iter = std::find_if(pJob->tags.begin(), pJob->tags.end(),
    [=](const std::string& tag)
    {
      return boost::starts_with(tag, kSessionIdTag);
    });

   if (iter == pJob->tags.end())
   {
      return systemError(boost::system::errc::protocol_error,
                         "Could not find session id tag for job",
                         ERROR_LOCATION);
   }

   size_t colonPos = iter->find(':');
   if (colonPos == std::string::npos || colonPos == iter->size() - 1)
   {
      return systemError(boost::system::errc::protocol_error,
                         "Invalid launcher id " + *iter,
                         ERROR_LOCATION);
   }

   *pSessionId = iter->substr(colonPos + 1);
   return Success();
}

Error sendJobSessionRequest(const http::Request& request,
                            const rstudio::job_launcher::impls::JobPtr& pJob,
                            const http::ResponseHandler& onResponse,
                            const http::ErrorHandler& onError)
{
   boost::shared_ptr<http::Request> pRequest(new http::Request());
   pRequest->assign(request);
   pRequest->setHeader(kRStudioUserIdentityDisplay, pJob->user);

   Error error = signRequest(*pRequest);
   if (error)
      return error;

   auto sendRequest = [=](const rstudio::job_launcher::client::SessionEndpoints& endpoints,
                          const http::ErrorHandler& errorHandler)
   {
      boost::shared_ptr<rstudio::job_launcher::client::SessionEndpoints> pEndpoints(
            new rstudio::job_launcher::client::SessionEndpoints(endpoints));
      launcherClient()->sendRequestToEndpoints(pEndpoints, pRequest, onResponse, onError);
   };

   std::string sessionId;
   error = getSessionIdFromJob(pJob, &sessionId);
   if (error)
      return error;

   rstudio::job_launcher::client::SessionEndpoint sessionEndpoint;
   if (getCachedSessionEndpoint(sessionId, pJob->user, &sessionEndpoint))
   {
      rstudio::job_launcher::client::SessionEndpoints endpoints;
      endpoints.push_back(sessionEndpoint);
      sendRequest(endpoints,
       [=](const Error&)
       {
          // cached endpoint no longer works - try to get latest endpoints
          Error error = launcherClient()->getJobEndpoints(pJob->id, kContainerSessionDefaultPort, pJob->user,
           [=](const rstudio::job_launcher::client::SessionEndpoints& endpoints)
           {
              sendRequest(endpoints, onError);
           }, onError);
          if (error)
             LOG_ERROR(error);
       });
   }
   else
   {
      // no cached endpoint so go fetch it
      error = launcherClient()->getJobEndpoints(pJob->id, kContainerSessionDefaultPort, pJob->user,
       [=](const rstudio::job_launcher::client::SessionEndpoints& endpoints)
       {
          sendRequest(endpoints, onError);
       }, onError);
   }
   return error;
}

Error signRequest(http::Request& request)
{
   return server_core::sessions::signRequest(getPrivateKey(), request);
}

boost::shared_ptr<rstudio::job_launcher::client::LauncherClient> launcherClient()
{
   return s_launcherClient;
}

bool getCachedSessionEndpoint(const std::string& sessionId,
                              const std::string& username,
                              rstudio::job_launcher::client::SessionEndpoint* pOutEndpoint)
{
   std::string key = sessionId + "." + username;
   return s_endpointCache.get(key, pOutEndpoint);
}

void cacheSessionEndpoint(const std::string& sessionId,
                          const std::string& username,
                          const rstudio::job_launcher::client::SessionEndpoint& endpoint)
{
   std::string key = sessionId + "." + username;
   s_endpointCache.insert(key, endpoint);
}

bool launcherSessionsEnabled(bool checkLicense)
{
   return getServerBoolOption(kLauncherSessionsEnabled) &&
         (!checkLicense || activation::launcherEnabled());
}

bool launcherJobsEnabled(unsigned checkFlags)
{
   bool checkLicense = checkFlags & JobsEnabledCheck::CHECK_LICENSE;
   bool checkCallbackSpecified = checkFlags & JobsEnabledCheck::CHECK_CALLBACK_SPECIFIED;

   if (checkLicense && !activation::launcherEnabled())
      return false;

   if (launcherSessionsEnabled(checkLicense))
   {
      return (checkCallbackSpecified) ?
         !getServerStringOption(kLauncherSessionsCallbackAddress).empty() :
         true;
   }
   else
   {
      // When using regular sessions, only need launcher to be configured
      // in order to support ad-hoc jobs.
      return !getServerStringOption(kLauncherAddress).empty();
   }
}

void applyConfiguredMounts(JobTypeScope scope, rstudio::job_launcher::impls::Job* pJob)
{
   for (const auto& mountEntry : s_mounts)
   {
      JobTypeScope mountScope = mountEntry.first;
      const auto& mount = mountEntry.second;

      // filter mount application based on JobType
      if (scope != JobTypeScope::ANY && mountScope != JobTypeScope::ANY && scope != mountScope)
         continue;

      rstudio::job_launcher::impls::Mount copy = mount;
      transformMount(pJob->user, &copy);
      pJob->mounts.push_back(copy);
   }
}

void applyMounts(rstudio::job_launcher::impls::Job* pJob)
{
   for (auto& mount: pJob->mounts)
      transformMount(pJob->user, &mount);
}

void applyConfiguredEnvironment(JobTypeScope scope,
                                rstudio::job_launcher::impls::Job* pJob,
                                core::system::Options* pOptions)
{
   const auto environment = (scope == JobTypeScope::ADHOC) ? s_adhocEnvironment : s_sessionEnvironment;
   for (const core::system::Option& env : environment)
   {
      core::system::Option copy = env;
      transformEnvVar(pJob->user, &copy);

      // stamp the environment on both the job and the rsession profile
      // this will make the env var available to both the container and the session process
      pJob->environment.push_back(copy);
      pOptions->push_back(copy);
   }
}

void applyEnvironment(rstudio::job_launcher::impls::Job* pJob)
{
   for (auto& env: pJob->environment)
   {
      transformEnvVar(pJob->user, &env);
   }
}

void applyConfiguredExposedPorts(JobTypeScope scope,
                                 rstudio::job_launcher::impls::Job* pJob)
{
   if (scope == JobTypeScope::SESSION)
   {
      // apply hard-coded ports first - these MUST always be present in a containerized session
      pJob->exposedPorts.emplace_back(safe_convert::stringTo<int>(kContainerSessionDefaultPort, 8788));
      pJob->exposedPorts.emplace_back(safe_convert::stringTo<int>(kSessionProxyDefaultPort, 8789));
   }

   // apply user-defined exposed ports
   const auto ports = (scope == JobTypeScope::ADHOC) ? s_adhocPorts : s_sessionPorts;
   for (const rstudio::job_launcher::impls::ExposedPort& port : ports)
   {
      pJob->exposedPorts.push_back(port);
   }
}

void applyExposedPorts(rstudio::job_launcher::impls::Job* pJob)
{
   // currently no transforms applied to ports
}

Error initialize()
{
   using namespace core::system;

   // RPC used to detect if ad-hoc launcher jobs are available; this needs to be
   // available even if job-launcher and/or launcher jobs are not
   session_rpc::addHandler("/job_launcher_rpc/jobs_feature_available",
                           boost::bind(&getJobsFeatureAvailableRpcHandler, _1, _2));

   // do not initialize if the job launcher has not been set up in config
   if (getServerStringOption(kLauncherAddress).empty())
      return Success();

   // add handler for launcher UI
   uri_handlers::addBlocking("/launcher", launcherHandler);

   if (launcherSessionsEnabled(false /*checkLicense*/))
   {
      // load launcher RSA keys
      // this is only needed when launcher sessions are in use
      // so session executables can verify signatures for integrity verification
      Error error = loadLauncherKeys();
      if (error)
         return error;
   }

   // container configuration files
   Error error = parseLauncherMountsFile();
   if (error)
      return error;

   error = parseLauncherEnvironmentFiles();
   if (error)
      return error;

   error = parseLauncherPortsFiles();
   if (error)
      return error;

   // initialize launcher rpc
   // we always do this if the job launcher information is available,
   // regardless of whether or not launcher sessions are enabled
   // (we might want to allow access to launcher jobs without launcher sessions, for example)
   error = rpc::initialize();
   if (error)
      return error;

   // initialize global client used by other server modules
   const std::string& port = getServerStringOption(kLauncherPort);
   if (port.empty())
   {
      s_launcherClient.reset(
               new rstudio::job_launcher::client::LauncherClient(server::server()->ioService(),
                                                                 getServerStringOption(kLauncherAddress)));
   }
   else
   {
      s_launcherClient.reset(
               new rstudio::job_launcher::client::LauncherClient(server::server()->ioService(),
                                                                 getServerStringOption(kLauncherAddress),
                                                                 port,
                                                                 getServerBoolOption(kLauncherUseSsl)));
   }

   error = s_launcherClient->initialize();
   if (error)
      return error;

   if (launcherSessionsEnabled(false))
   {
      // ensure that the running server user is a Job Launcher admin
      // this is required for impersonation of various users to work properly
      // and without it, various launcher features will not work correctly
      ensureServerUserIsLauncherAdmin();
   }

   return Success();
}

} // namespace job_launcher
} // namespace server
} // namespace rstudio
