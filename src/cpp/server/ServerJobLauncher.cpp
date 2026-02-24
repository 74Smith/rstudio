/*
 * ServerJobLauncher.cpp
 *
 * Copyright (C) 2022 by RStudio, PBC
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

#include <string>

#include <boost/algorithm/hex.hpp>
#include <boost/algorithm/string.hpp>
#include <boost/shared_ptr.hpp>

#include <core/ExponentialBackoff.hpp>
#include <core/FileLock.hpp>
#include <core/FileSerializer.hpp>
#include <core/LogOptions.hpp>
#include <core/collection/LruCache.hpp>
#include <core/http/AsyncServer.hpp>
#include <core/http/AuthCookies.hpp>
#include <core/http/Cookie.hpp>
#include <core/http/LocalStreamAsyncClient.hpp>
#include <core/http/TcpIpAsyncClient.hpp>
#include <core/http/TcpIpAsyncClientSsl.hpp>
#include <core/http/URL.hpp>
#include <core/http/Util.hpp>
#include <core/json/JsonRpc.hpp>
#include <core/r_util/RVersionsPosix.hpp>
#include <core/SocketRpc.hpp>
#include <core/system/Crypto.hpp>
#include <core/system/PosixGroup.hpp>
#include <core/system/User.hpp>
#include <core/system/Xdg.hpp>
#include <core/system/encryption/Encryption.hpp>
#include "core/system/Environment.hpp"
#include <core/text/DcfParser.hpp>

#include <server_core/AuditDatabase.hpp>
#include <server_core/SecureDictionary.hpp>
#include <server_core/SecureKeyFile.hpp>
#include <server_core/UrlPorts.hpp>
#include <server_core/http/SecureCookie.hpp>
#include <server_core/launcher/LauncherConstants.hpp>
#include <server_core/sessions/SessionSignature.hpp>

#include "./audited_jobs/AuditedJobStore.hpp"
#include <server/DBSessionStoragePolicy.hpp>
#include <server/ServerConstants.hpp>
#include <server/ServerObject.hpp>
#include <server/ServerOptions.hpp>
#include <server/ServerOptionsOverlay.hpp>
#include <server/ServerPasswordManager.hpp>
#include <server/ServerUriHandlers.hpp>
#include <server/auth/ServerAuthHandler.hpp>
#include <server/auth/api/AuthTokenStore.hpp>
#include <server/code_server/CodeServer.hpp>
#include <server/gatekeeper/FeatureGating.hpp>
#include <server/job_launcher/LauncherConfigValidator.hpp>
#include <server/jupyter/Jupyter.hpp>
#include <server/positron/Positron.hpp>
#include <server/session/ServerSessionProxy.hpp>
#include <server/session/ServerSessionProxyOverlay.hpp>
#include <server/session/ServerSessionRpc.hpp>
#include <server/session/SessionRefreshTokenManager.hpp>
#include <server/vscode/VSCode.hpp>

#include <session/SessionConstants.hpp>
#include <session/SessionOptionsOverlay.hpp>
#include <session/SessionRoute.hpp>
#include <session/SessionWorkspaces.hpp>
#include <session/projects/SessionProjectSharing.hpp>

#include <monitor/MonitorConstants.hpp>

#include "ServerActivation.hpp"
#include "ServerEnvVars.hpp"
#include "ServerJobLauncherParams.hpp"
#include "ServerJobLauncherRpc.hpp"
#include "ServerMetrics.hpp"
#include "ServerPAMAuthOverlay.hpp"
#include "ServerPyVersions.hpp"
#include "ServerUserProfiles.hpp"
#include "load_balancer/LoadBalancer.hpp"
#include "load_balancer/LoadBalancerDb.hpp"
#include "openid_auth/TokenStore.hpp"
#include "server-config.h"


#define kPrivateKey "pk"
#define kLauncherMountsFile "launcher-mounts"
#define kLauncherEnvFile "launcher-env"
#define kLauncherPortsFile "launcher-ports"

#define kInvalidPropertyError "invalidProperty"

static constexpr const char* kPositronEnforcedSettingsEnvVar = "POSITRON_ENFORCED_SETTINGS";

using namespace rstudio::core;
using namespace rstudio::core::system;
using namespace boost::placeholders;
using namespace rstudio::server::audited_jobs;

namespace rstudio {
namespace server {
namespace job_launcher {

const char* kRSessionPortRegex =
    "Listener bound to address [\\S]+ port ([\\d]+)(\\shttps)?\n";

namespace {

// endpoint cache
collection::LruCache<std::string,
                     rstudio::job_launcher::client::SessionEndpoint>
    s_endpointCache(2000);

// session job status cache
collection::LruCache<std::string, std::string> s_jobStatusCache(2000);

// key variables
std::string s_publicKey;
boost::shared_ptr<secure_dictionary::SecureDictionary> s_secureDict;

// client variable
boost::shared_ptr<rstudio::job_launcher::client::LauncherClient>
    s_launcherClient;

// mounts to apply to container jobs
std::vector<MountConfigEntry> s_mounts;

// environment variables to apply to container jobs
std::vector<EnvironmentConfigEntry> s_environment;

// ports to open for container jobs
std::vector<PortConfigEntry> s_ports;

// allowed R container images
std::set<std::string> s_sessionContainerImages;
std::set<std::string> s_adhocJobContainerImages;

WorkbenchScope workbenchScopeFromSessionScope(const r_util::SessionScope& scope)
{
   if (scope.isVSCode())
      return WorkbenchScope::VS_CODE;
   else if (scope.isPositron())
      return WorkbenchScope::POSITRON;
   else if (scope.isJupyter())
      return scope.isJupyterLab() ? WorkbenchScope::JUPYTER_LAB
                                  : WorkbenchScope::JUPYTER_NOTEBOOK;
   else
      return WorkbenchScope::RSTUDIO;
}

Error parseJobTypeString(const std::string& jobType,
                         JobTypeScope defaultType,
                         JobTypeScope* pScope)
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
   {
      Error error =
          systemError(boost::system::errc::protocol_error,
                      "JobType must be one of 'any', 'adhoc', or 'session'",
                      ERROR_LOCATION);
      error.addProperty(kInvalidPropertyError, 1);
      return error;
   }
   return Success();
}

Error parseWorkbenchTypeString(const std::string& workbenchType,
                               WorkbenchScope defaultType,
                               WorkbenchScope* pScope)
{
   if (workbenchType.empty())
      *pScope = defaultType;
   else if (workbenchType == "any")
      *pScope = WorkbenchScope::ANY;
   else if (boost::iequals(workbenchType, "rstudio"))
      *pScope = WorkbenchScope::RSTUDIO;
   else if (jupyter::isJupyterLab(workbenchType))
      *pScope = WorkbenchScope::JUPYTER_LAB;
   else if (jupyter::isJupyterNotebook(workbenchType))
      *pScope = WorkbenchScope::JUPYTER_NOTEBOOK;
   else if (vscode::isVsCode(workbenchType))
      *pScope = WorkbenchScope::VS_CODE;
   else if (positron::isPositron(workbenchType))
      *pScope = WorkbenchScope::POSITRON;
   else
   {
      Error error =
          systemError(boost::system::errc::protocol_error,
                      "Workbench must be one of 'any', 'rstudio', 'vs code', "
                      "'positron', 'jupyterlab', or 'jupyter notebook'",
                      ERROR_LOCATION);
      error.addProperty(kInvalidPropertyError, 1);
      return error;
   }
   return Success();
}

Error keyDatabaseReadError(const FilePath& keyFile)
{
   return systemError(
       boost::system::errc::no_such_file_or_directory,
       "The RSA key file " + keyFile.getAbsolutePath() +
           " was not found on this node, and the "
           "attempt to read the key from the database failed. " +
           "Ensure the node has access to the database to continue.",
       ERROR_LOCATION);
}

std::string getPrivateKey() { return s_secureDict->get(kPrivateKey); }

Error generateKeyFiles(const FilePath& publicKeyPath,
                       const FilePath& privateKeyPath)
{
   Error error =
       core::system::crypto::generateRsaKeyFiles(publicKeyPath, privateKeyPath);
   if (error)
   {
      LOG_ERROR_MESSAGE("Cannot generate launcher session RSA key files at " +
                        publicKeyPath.getAbsolutePath() + " and " +
                        privateKeyPath.getAbsolutePath());
      return error;
   }

   // change modes so public key is readable by all
   error =
       publicKeyPath.changeFileMode(core::FileMode::USER_READ_WRITE_ALL_READ);
   if (error)
      return error;

   // change mode so private key is only readable by user
   error = privateKeyPath.changeFileMode(core::FileMode::USER_READ_WRITE);
   if (error)
      return error;

   LOG_INFO_MESSAGE(
       "Successfully generated launcher session RSA key files at " +
       publicKeyPath.getAbsolutePath() + " and " +
       privateKeyPath.getAbsolutePath());
   return Success();
}

Error generateKeyFilesWithKeys(const std::string& privateKey,
                               const std::string& publicKey,
                               const FilePath& privateKeyPath,
                               const FilePath& publicKeyPath)
{
   Error error = writeStringToFile(privateKeyPath, privateKey);
   if (error)
   {
      LOG_ERROR_MESSAGE("Cannot generate launcher sessions RSA key file at " +
                        privateKeyPath.getAbsolutePath());
      return error;
   }

   error = writeStringToFile(publicKeyPath, publicKey);
   if (error)
   {
      LOG_ERROR_MESSAGE("Cannot generate launcher sessions RSA key file at " +
                        publicKeyPath.getAbsolutePath());
      return error;
   }

   // change modes so public key is readable by all
   error =
       publicKeyPath.changeFileMode(core::FileMode::USER_READ_WRITE_ALL_READ);
   if (error)
      return error;

   // change mode so private key is only readable by user
   error = privateKeyPath.changeFileMode(core::FileMode::USER_READ_WRITE);
   if (error)
      return error;

   LOG_INFO_MESSAGE(
       "Successfully generated launcher session RSA key files at " +
       publicKeyPath.getAbsolutePath() + " and " +
       privateKeyPath.getAbsolutePath());
   return Success();
}

Error loadLauncherKeys()
{
   // validate that the rsa public/private keys exist
   FilePath privateKey = core::system::xdg::findSystemConfigFile(
       "launcher private key", "launcher.pem");
   FilePath publicKey = core::system::xdg::findSystemConfigFile(
       "launcher public key", "launcher.pub");

   // if we are in load balancing mode and the keys are not generated, then read
   // the keys from the database. if the keys are not in the database, then we
   // will generate them
   bool missingKey = !(privateKey.exists() && publicKey.exists());
   if (missingKey && load_balancer::isLoadBalanced())
   {
      std::string privateKeyStr;
      std::string publicKeyStr;

      // If we cannot connect to the database, fail rather than generate keys
      boost::shared_ptr<database::IConnection> dbConnection;
      Error dbError = load_balancer::verifyConnection(
          &dbConnection, "job launcher config read");
      if (dbError)
      {
         LOG_ERROR(dbError);
         return keyDatabaseReadError(privateKey);
      }

      dbError = load_balancer::readLauncherKeys(
          &publicKeyStr, &privateKeyStr, dbConnection);
      if (dbError)
      {
         LOG_ERROR(dbError);
         return keyDatabaseReadError(privateKey);
      }

      if (!publicKeyStr.empty() && !privateKeyStr.empty())
      {
         Error error = generateKeyFilesWithKeys(
             privateKeyStr, publicKeyStr, privateKey, publicKey);
         if (error)
            return error;
         missingKey = false;
      }
   }

   // otherwise generate them automatically if they do not exist
   if (missingKey)
   {
      Error error = generateKeyFiles(publicKey, privateKey);
      if (error)
         return error;
   }

   // ensure the private key is only user-readable
   FileMode fileMode = FileMode::USER_READ_WRITE_ALL_READ;
   Error error = privateKey.getFileMode(fileMode);
   if (error && (error.getCode() != boost::system::errc::not_supported))
      return error;

   if (fileMode != FileMode::USER_READ_WRITE)
   {
      return systemError(
          boost::system::errc::permission_denied,
          "The config file " + privateKey.getAbsolutePath() +
              " must have "
              "user read/write permissions (to protect its contents). "
              "Please change its permissions to user read/write as "
              "follows: sudo chmod 0600 " +
              privateKey.getAbsolutePath(),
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

std::string getField(const std::map<std::string, std::string>& fields,
                     const std::string& fieldName)
{
   auto iter = fields.find(fieldName);
   if (iter == fields.end())
      return std::string();

   return string_utils::trimWhitespace(iter->second);
}

Error parseLauncherMount(int lineNumber,
                         const std::map<std::string, std::string>& fields,
                         JobTypeScope* pJobScope,
                         WorkbenchScope* pWorkbenchScope,
                         std::string* pCluster,
                         std::vector<std::string>* groups,
                         rstudio::job_launcher::impls::Mount* pMount)
{
   using namespace rstudio::job_launcher::impls;

   std::string mountType = getField(fields, "MountType");
   std::string mountPath = getField(fields, "MountPath");
   std::string host = getField(fields, "Host");
   *pCluster = getField(fields, "Cluster");

   // mount type is a newer edition - back when the only mounts supported were
   // host and nfs, this was not required. for backwards compatibility, if it
   // is not set, attempt to infer it
   if (mountType.empty())
   {
      std::string lineNumberStr = safe_convert::numberToString(lineNumber);
      mountType = host.empty() ? "Host" : "Nfs";
      LOG_WARNING_MESSAGE("Launcher mount on line " + lineNumberStr +
                          " specified without a MountType, inferred to be " +
                          mountType +
                          " - it is strongly recommended "
                          "that all mounts within the " kLauncherMountsFile
                          " file explicitly specify "
                          "the desired mount type");
   }

   bool readOnly = (boost::iequals(getField(fields, "ReadOnly"), "true"));

   std::string jobType = getField(fields, "JobType");
   Error error = parseJobTypeString(jobType, JobTypeScope::ANY, pJobScope);
   if (error)
      return error;

   // allow WorkbenchType or Workbench - originally named WorkbenchType, but
   // this was confusing
   std::string workbenchType = getField(fields, "WorkbenchType");
   if (workbenchType.empty())
      workbenchType = getField(fields, "Workbench");
   error = parseWorkbenchTypeString(
       workbenchType, WorkbenchScope::ANY, pWorkbenchScope);
   if (error)
      return error;

   if (mountPath.empty())
   {
      return systemError(boost::system::errc::protocol_error,
                         "MountPath must be specified to indicate where the "
                         "data should be mounted to",
                         ERROR_LOCATION);
   }

   pMount->mountPath = mountPath;
   pMount->readOnly = readOnly;

   auto groupString = getField(fields, "Groups");
   if (!groupString.empty())
   {
      // Split groups string into individual group names.
      boost::split(*groups, groupString, boost::is_any_of(","));
      // Trim off leading and trailing whitespace.
      for (auto& grp : *groups)
      {
         boost::algorithm::trim(grp);

         std::sort(
             groups->begin(),
             groups
                 ->end()); // When we process this later it needs to be sorted.}
      }
   }

   if (boost::iequals(mountType, "host"))
   {
      std::string path = getField(fields, "Path");
      if (path.empty())
      {
         return systemError(boost::system::errc::protocol_error,
                            "Path must be specified for 'Host' mounts to "
                            "indicate where the data source lives",
                            ERROR_LOCATION);
      }

      pMount->mountSource = MountSource(HostMount(path));
   }
   else if (boost::iequals(mountType, "nfs"))
   {
      std::string path = getField(fields, "Path");
      if (path.empty())
      {
         return systemError(boost::system::errc::protocol_error,
                            "Path must be specified for 'Nfs' mounts to "
                            "indicate where the data source lives",
                            ERROR_LOCATION);
      }
      pMount->mountSource = MountSource(NfsMount(host, path));
   }
   else if (boost::iequals(mountType, "cephfs"))
   {
      std::string monitorsStr = getField(fields, "Monitors");
      if (monitorsStr.empty())
      {
         return systemError(boost::system::errc::protocol_error,
                            "A comma-separated list of monitors must be  "
                            "specified for 'CephFs' mounts",
                            ERROR_LOCATION);
      }

      // separate the monitors into a vector
      std::vector<std::string> monitors;
      boost::split(monitors, monitorsStr, boost::is_any_of(","));

      // all other fields are optional
      std::string path = getField(fields, "Path");
      std::string user = getField(fields, "User");
      std::string secretFile = getField(fields, "SecretFile");
      std::string secretRef = getField(fields, "SecretRef");
      pMount->mountSource =
          MountSource(CephFsMount(monitors, path, user, secretFile, secretRef));
   }
   else if (boost::iequals(mountType, "glusterfs"))
   {
      std::string path = getField(fields, "Path");
      if (path.empty())
      {
         return systemError(boost::system::errc::protocol_error,
                            "Path must be specified for 'GlusterFs' mounts",
                            ERROR_LOCATION);
      }

      std::string endpoints = getField(fields, "Endpoints");
      if (endpoints.empty())
      {
         return systemError(
             boost::system::errc::protocol_error,
             "Endpoints must be specified for 'GlusterFs' mounts",
             ERROR_LOCATION);
      }

      pMount->mountSource = MountSource(GlusterFsMount(endpoints, path));
   }
   else if (boost::iequals(mountType, "azurefile"))
   {
      std::string secretName = getField(fields, "SecretName");
      if (secretName.empty())
      {
         return systemError(
             boost::system::errc::protocol_error,
             "SecretName must be specified for 'AzureFile' mounts",
             ERROR_LOCATION);
      }

      std::string shareName = getField(fields, "ShareName");
      if (shareName.empty())
      {
         return systemError(
             boost::system::errc::protocol_error,
             "ShareName must be specified for 'AzureFile' mounts",
             ERROR_LOCATION);
      }

      pMount->mountSource = MountSource(AzureFileMount(secretName, shareName));
   }
   else if (boost::iequals(mountType, "kubernetespersistentvolumeclaim"))
   {
      std::string claimName = getField(fields, "ClaimName");
      if (claimName.empty())
      {
         return systemError(boost::system::errc::protocol_error,
                            "ClaimName must be specified for "
                            "'KubernetesPersistentVolumeClaim' mounts",
                            ERROR_LOCATION);
      }

      json::Object mountObj;
      mountObj["claimName"] = claimName;

      std::string subPath = getField(fields, "SubPath");
      if (!subPath.empty())
         mountObj["subPath"] = subPath;

      pMount->mountSource =
          MountSource("kubernetesPersistentVolumeClaim", mountObj);
   }
   else if (boost::iequals(mountType, "passthrough"))
   {
      std::string filePathStr = getField(fields, "FilePath");
      if (filePathStr.empty())
      {
         return systemError(
             boost::system::errc::protocol_error,
             "FilePath must be specified for 'Passthrough' mounts",
             ERROR_LOCATION);
      }

      FilePath passthroughFile(filePathStr);
      std::string contents;

      Error error = core::readStringFromFile(passthroughFile, &contents);
      if (error)
      {
         error.addProperty("description",
                           "Could not read passthrough mount file contents");
         return error;
      }

      json::Object mountObj;
      error = mountObj.parse(contents);
      if (error)
      {
         error.addProperty("description",
                           "Passthrough mount file " +
                               passthroughFile.getAbsolutePath() +
                               " does not contain a valid JSON object");
         return error;
      }

      pMount->mountSource = MountSource(PassthroughMount(mountObj));
   }
   else
   {
      return systemError(boost::system::errc::protocol_error,
                         "Unsupported mount type '" + mountType +
                             "' specified in " kLauncherMountsFile,
                         ERROR_LOCATION);
   }

   return Success();
}

Error parseLauncherMountsFile(const FilePath& mountsFile)
{
   using namespace rstudio::job_launcher::impls;

   std::string contents;

   // mounts are not required - if not found just skip
   if (!mountsFile.exists())
      return Success();

   Error error = text::parseMultiDcfFile(
       mountsFile,
       true,
       [](int lineNumber,
          const std::map<std::string, std::string>& mountEntry) -> Error
       {
          JobTypeScope jobScope;
          WorkbenchScope workbenchScope;
          std::string cluster;
          Mount mount;
          std::vector<std::string> groups;

          Error error = parseLauncherMount(lineNumber,
                                           mountEntry,
                                           &jobScope,
                                           &workbenchScope,
                                           &cluster,
                                           &groups,
                                           &mount);
          if (error)
             return error;

          s_mounts.push_back(
              {jobScope, workbenchScope, cluster, mount, groups});
          return Success();
       });

   return error;
}

class MountTransformVisitor : public boost::static_visitor<void>
{
 public:
   MountTransformVisitor(const std::string& user,
                         rstudio::job_launcher::impls::MountSource& mountSource)
       : user_(user), mountSource_(mountSource)
   {
   }

   void operator()(rstudio::job_launcher::impls::HostMount& mount) const
   {
      return transform(mountSource_.source["path"]);
   }

   void operator()(rstudio::job_launcher::impls::NfsMount& mount) const
   {
      return transform(mountSource_.source["path"]);
   }

   void operator()(rstudio::job_launcher::impls::CephFsMount& mount) const
   {
      return transform(mountSource_.source["path"]);
   }

   void operator()(rstudio::job_launcher::impls::GlusterFsMount& mount) const
   {
      return transform(mountSource_.source["path"]);
   }

   void operator()(rstudio::job_launcher::impls::AzureFileMount& mount) const {}

   void operator()(rstudio::job_launcher::impls::PassthroughMount& mount) const
   {
   }

   void transform(json::Value path) const
   {
      std::string pathStr = path.getString();

      // replace all special variables with the correct value
      boost::replace_all(pathStr, "{USER}", user_);

      path = pathStr;
   }

 private:
   std::string user_;
   rstudio::job_launcher::impls::MountSource& mountSource_;
};

Error parseEnvironmentString(const std::string& environmentStr,
                             core::system::Options* pEnv)
{
   // split the environment variables by line (one variable on each line)
   std::vector<std::string> envVars;
   boost::algorithm::split(
       envVars, environmentStr, boost::algorithm::is_any_of("\n"));

   for (const std::string& line : envVars)
   {
      std::string envVarStr = string_utils::trimWhitespace(line);
      size_t pos = envVarStr.find('=');
      if (pos == std::string::npos)
      {
         Error error = systemError(boost::system::errc::protocol_error,
                                   "Invalid environment variable: " + envVarStr,
                                   ERROR_LOCATION);
         error.addProperty(kInvalidPropertyError, 1);
         return error;
      }

      pEnv->emplace_back(envVarStr.substr(0, pos), envVarStr.substr(pos + 1));
   }

   return Success();
}

Error parseLauncherEnvironmentFile(const FilePath& envFile)
{
   // environment variable overrides are not required
   if (!envFile.exists())
      return Success();

   // attempt to read extended DCF format first
   Error error = text::parseMultiDcfFile(
       envFile,
       true,
       [](int, const std::map<std::string, std::string>& fields) -> Error
       {
          std::string cluster = getField(fields, "Cluster");

          std::string jobType = getField(fields, "JobType");
          JobTypeScope jobScope;
          Error error =
              parseJobTypeString(jobType, JobTypeScope::ANY, &jobScope);
          if (error)
             return error;

          // allow WorkbenchType or Workbench - originally named WorkbenchType,
          // but this was confusing
          std::string workbenchType = getField(fields, "WorkbenchType");
          if (workbenchType.empty())
             workbenchType = getField(fields, "Workbench");
          WorkbenchScope workbenchScope;
          error = parseWorkbenchTypeString(
              workbenchType, WorkbenchScope::ANY, &workbenchScope);
          if (error)
             return error;

          std::string envStr = getField(fields, "Environment");
          core::system::Options env;
          error = parseEnvironmentString(envStr, &env);
          if (error)
             return error;

          s_environment.push_back({jobScope, workbenchScope, cluster, env});
          return Success();
       });

   // if we successfully parsed the file as DCF format, then return success
   if (!error)
      return Success();

   // if the file is DCF but improperly constructed, return the error
   if (!error.getProperty(kInvalidPropertyError).empty())
      return error;

   // otherwise, we will attempt to read the file in its legacy format
   core::system::Options env;
   error = readCollectionFromFile<core::system::Options>(
       envFile,
       &env,
       [=](const std::string& line, core::system::Option* pPair)
       {
          // filter out comments
          if (boost::starts_with(line, "#"))
             return ReadCollectionIgnoreLine;

          size_t pos = line.find('=');
          if (pos == std::string::npos)
             return ReadCollectionIgnoreLine;

          pPair->first = line.substr(0, pos);
          pPair->second = line.substr(pos + 1);

          return ReadCollectionAddLine;
       });

   s_environment.push_back(
       {JobTypeScope::ANY, WorkbenchScope::ANY, std::string(), env});
   return error;
}

Error parsePortsString(const std::string& portsStr, ExposedPorts* pPorts)
{
   // split the ports by line (one port on each line)
   std::vector<std::string> ports;
   boost::algorithm::split(ports, portsStr, boost::algorithm::is_any_of("\n"));

   for (const std::string& line : ports)
   {
      std::string portStr = string_utils::trimWhitespace(line);
      int portNumber = safe_convert::stringTo(portStr, 0);
      if (portNumber == 0)
      {
         return systemError(boost::system::errc::protocol_error,
                            "Invalid port specified: " + portStr,
                            ERROR_LOCATION);
      }

      pPorts->emplace_back(portNumber);
   }

   return Success();
}

Error parseLauncherPortsFile(const FilePath& portsFile)
{
   // exposed ports are not required
   if (!portsFile.exists())
      return Success();

   // attempt to read extended DCF format first
   Error error = text::parseMultiDcfFile(
       portsFile,
       true,
       [](int, const std::map<std::string, std::string>& fields) -> Error
       {
          std::string cluster = getField(fields, "Cluster");

          std::string jobType = getField(fields, "JobType");
          JobTypeScope jobScope;
          Error error =
              parseJobTypeString(jobType, JobTypeScope::ANY, &jobScope);
          if (error)
             return error;

          // allow WorkbenchType or Workbench - originally named WorkbenchType,
          // but this was confusing
          std::string workbenchType = getField(fields, "WorkbenchType");
          if (workbenchType.empty())
             workbenchType = getField(fields, "Workbench");
          WorkbenchScope workbenchScope;
          error = parseWorkbenchTypeString(
              workbenchType, WorkbenchScope::ANY, &workbenchScope);
          if (error)
             return error;

          std::string portsStr = getField(fields, "Ports");
          ExposedPorts ports;
          error = parsePortsString(portsStr, &ports);
          if (error)
             return error;

          s_ports.push_back({jobScope, workbenchScope, cluster, ports});
          return Success();
       });

   // if we successfully parsed the file as DCF format, then return success
   if (!error)
      return Success();

   // if the file is DCF but improperly constructed, return the error
   if (!error.getProperty(kInvalidPropertyError).empty())
      return error;

   // otherwise, we will attempt to read the file in its legacy format
   ExposedPorts ports;
   error = readCollectionFromFile<ExposedPorts>(
       portsFile,
       &ports,
       [=](const std::string& line,
           rstudio::job_launcher::impls::ExposedPort* pPort)
       {
          // filter out comments
          if (boost::starts_with(line, "#"))
             return ReadCollectionIgnoreLine;

          int portNumber = safe_convert::stringTo(line, 0);
          if (portNumber == 0)
             return ReadCollectionIgnoreLine;

          pPort->targetPort = portNumber;
          return ReadCollectionAddLine;
       });

   s_ports.push_back(
       {JobTypeScope::ANY, WorkbenchScope::ANY, std::string(), ports});
   return error;
}

void launcherHandler(const http::Request& request, http::Response* pResponse)
{
   FilePath wwwPath(options().getOverlayOption(kLauncherWwwPath));

   pResponse->setCacheableFile(
       wwwPath.completePath(http::util::pathAfterPrefix(request, "/launcher/")),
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
            (*pArgs)[i + 1] = argValue;

         return;
      }
   }
}

Error getIsContainerSession(
    const boost::shared_ptr<rstudio::job_launcher::client::LauncherClient>&
        launcherClient,
    const std::string& containerImage,
    const std::string& cluster,
    const std::string& username,
    const boost::function<void(SessionContainerInfo)>& onSuccess,
    const http::ErrorHandler& onError)
{
   SessionContainerInfo containerInfo;
   bool hasImage = !containerImage.empty();
   if (!hasImage &&
       getServerStringOption(kLauncherSessionsContainerImage).empty())
   {
      // we only will say the session should use containers if we have a default
      // container image to use otherwise, it is unknown whether or not
      // containers should have been used - this should have come from the UI,
      // but since it didn't that means that the user didn't fill it out or the
      // UI was bypassed entirely - in this case, we respect the server option
      containerInfo.useHostPorts = true;
      onSuccess(containerInfo);
      return Success();
   }

   // Whether the job has an image or not, we need to check whether containers
   // use the host network so we know if external ports are required. We can
   // look for a default image while we're at it.
   //
   // TODO: Either a plugin supports containers or it doesn't, we could cache
   // these lookups indefinitely and avoid the overhead of making this request
   // on each job submission.
   auto handler = [=](const json::Object& cluster) mutable
   {
      std::string defaultImage;
      Error error = json::getOptionalParam(
          cluster, "defaultImage", std::string(), &defaultImage);
      if (error)
      {
         onError(error);
         return;
      }
      hasImage = hasImage || !defaultImage.empty();

      if (!hasImage)
      {
         // Non-container jobs *always* use the host network.
         containerInfo.useHostPorts = true;
         onSuccess(containerInfo);
         return;
      }

      error = json::getOptionalParam(cluster,
                                     "containersUseHostNetwork",
                                     false,
                                     &containerInfo.useHostPorts);
      if (error)
      {
         onError(error);
         return;
      }

      error = json::getOptionalParam(cluster,
                                     "supportsInitContainers",
                                     false,
                                     &containerInfo.supportsInitContainers);
      if (error)
      {
         onError(error);
         return;
      }
      containerInfo.isContainerSession = true;
      onSuccess(containerInfo);
   };
   return launcherClient->getCluster(cluster, username, handler, onError);
}

void getJobsFeatureAvailableRpcHandler(
    const std::string& username,
    boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   json::JsonRpcRequest jsonRequest;
   if (!rpc::validateRpcRequest(pConnection, &jsonRequest))
      return;
   json::setJsonRpcResult(job_launcher::launcherJobsEnabled(
                              job_launcher::JobsEnabledCheck::CHECK_ALL),
                          &pConnection->response());
   pConnection->writeResponse();
}

void ensureServerUserIsLauncherAdmin()
{
   const std::string& port = getServerStringOption(kLauncherPort);
   if (port.empty())
      LOG_DEBUG_MESSAGE(
          "Starting check that server-user: " + options().serverUser() +
          " is admin launcher using unix socket: " +
          getServerStringOption(kLauncherAddress));
   else
      LOG_DEBUG_MESSAGE(
          "Starting check that server-user: " + options().serverUser() +
          " is admin for launcher using tcp: " +
          getServerStringOption(kLauncherAddress) + ":" +
          getServerStringOption(kLauncherPort));

   auto getUserInfo = [](ExponentialBackoffPtr pBackoff)
   {
      auto stopServer = []()
      {
         LOG_WARNING_MESSAGE("Stopping server...");

         Error error = core::system::killProcess(::getpid(), SIGTERM);
         if (error)
            LOG_ERROR(error);
      };

      launcherClient()->getUser(
          options().serverUser(),
          [=](const json::Object& user)
          {
             bool isAdmin;
             Error error = json::readObject(user, "isAdmin", isAdmin);
             if (error)
             {
                LOG_ERROR(error);
                LOG_ERROR_MESSAGE("Unable to determine if server user is a Job "
                                  "Launcher admin - "
                                  "please ensure that the rserver.conf "
                                  "server-user's group matches the "
                                  "Job Launcher admin-group parameter");
                stopServer();
                return;
             }

             if (!isAdmin)
             {
                LOG_ERROR_MESSAGE("server-user is not a Job Launcher admin - "
                                  "you must ensure that the rserver.conf "
                                  "server-user's group matches the "
                                  "Job Launcher admin-group parameter in order "
                                  "to correctly use the launcher");
                stopServer();
             }
          },
          [=](const Error& error)
          {
             const std::string& lport = getServerStringOption(kLauncherPort);
             if (lport.empty())
                LOG_ERROR_MESSAGE("Error in getUser request to launcher to see "
                                  "if server-user: " +
                                  options().serverUser() +
                                  " is launcher admin using unix socket: " +
                                  getServerStringOption(kLauncherAddress));
             else
                LOG_ERROR_MESSAGE(
                    "Error in getUser request to launcher to see if "
                    "server-user: " +
                    options().serverUser() + " is launcher admin using tcp: " +
                    getServerStringOption(kLauncherAddress) + ":" + lport);
             LOG_ERROR(error);

             // keep trying
             bool keepTrying = pBackoff->next();
             if (!keepTrying)
             {
                // we have tried to determine if the server user is a launcher
                // admin but we are continuously failing to connect - stop the
                // server as this is an unrecoverable error condition
                LOG_ERROR_MESSAGE(
                    "Could not get user information from Job Launcher");
                stopServer();
             }
          });
   };

   ExponentialBackoffPtr exponentialBackoff =
       boost::make_shared<ExponentialBackoff>(
           server::server()->ioContext(),
           boost::posix_time::milliseconds(500),
           boost::posix_time::milliseconds(5000),
           25, // approximately 2 minutes
           getUserInfo);
   exponentialBackoff->next();
}

void transformMount(const std::string& user,
                    rstudio::job_launcher::impls::Mount* pMount)
{
   boost::replace_all(pMount->mountPath, "{USER}", user);

   if (pMount->mountSource.mount)
   {
      MountTransformVisitor visitor(user, pMount->mountSource);
      boost::apply_visitor(visitor, pMount->mountSource.mount.get());
   }
   else if (pMount->mountSource.type == "kubernetesPersistentVolumeClaim")
   {
      // persistent volume claims are kubernetes-only, so we cannot switch
      // on the type like a common mount
      if (pMount->mountSource.source.hasMember("subPath"))
      {
         MountTransformVisitor visitor(user, pMount->mountSource);
         visitor.transform(pMount->mountSource.source["subPath"]);
      }
   }
}

void transformEnvVar(const std::string& user, core::system::Option* pEnv)
{
   boost::replace_all(pEnv->second, "{USER}", user);
}

Error validateGatedFeatureConfigurations()
{
   Error error;
   if (!gatekeeper::isFeatureAllowed(core::gatekeeper::OffHostExecution,
                                     &error))
   {
      // if off-host execution is not allowed, then the following options should
      // not be set
      bool invalidConfig = false;
      if (!getServerStringOption(kLauncherSessionsContainerImage).empty())
      {
         LOG_WARNING_MESSAGE(
             "The server is configured to use a session container image, but"
             " off-host execution is not supported by the license. "
             "Please remove the " kLauncherSessionsContainerImage
             " option from rserver.conf.");
         invalidConfig = true;
      }
      if (getServerBoolOption(kLauncherSessionsContainerRunAsRoot))
      {
         LOG_WARNING_MESSAGE(
             "The server is configured to run launcher session containers as "
             "root,"
             " but off-host execution is not supported by the license."
             " Please remove " kLauncherSessionsContainerRunAsRoot
             " from rserver.conf or set " kLauncherSessionsContainerRunAsRoot
             "=0");
         invalidConfig = true;
      }
      if (invalidConfig)
         return error;
   }
   return Success();
}

Error parseLauncherSessionsContainerImages()
{
   std::string imagesStr =
       getServerStringOption(kLauncherSessionsContainerImages);
   if (!imagesStr.empty())
   {
      boost::algorithm::split(
          s_sessionContainerImages, imagesStr, boost::is_any_of(","));
      Error error;
      if (!gatekeeper::isFeatureAllowed(core::gatekeeper::OffHostExecution,
                                        &error))
      {
         LOG_WARNING_MESSAGE(
             "The server is configured to run launcher session containers, but"
             " off-host execution is not supported by the license. "
             "Please remove the " kLauncherSessionsContainerImages
             " option from rserver.conf.");
         return error;
      }
   }
   return Success();
}

Error parseAdhocJobsContainerImages()
{
   std::string imagesStr =
       getServerStringOption(kLauncherAdhocJobsContainerImages);
   if (!imagesStr.empty())
   {
      boost::algorithm::split(
          s_adhocJobContainerImages, imagesStr, boost::is_any_of(","));
      Error error;
      if (!gatekeeper::isFeatureAllowed(core::gatekeeper::OffHostExecution,
                                        &error))
         return error;
   }
   return Success();
}

/*
 * Unix versus sssd group names can differ in a variety of ways. The sssd group
 * names can have whitespace, and non-ascii chars. Some unix variants won't
 * support period or underscore and must be under 32 chars. Because of the
 * variability and risk of conflicting names, we make only a few safe
 * replacements knowing that rserver-launcher will try a canonical name if
 * createGroup fails.
 */
std::string convertToUnixGroupName(std::string groupName, GidType groupId)
{
   // Avoid possible name conflicts and limit size of command-line options
   if (groupName.length() > 32)
   {
      return "rstudio-group-" + std::to_string(groupId);
   }

   for (std::string::iterator it = groupName.begin(); it != groupName.end();
        ++it)
   {
      if (*it == ' ' || *it == '\t' || *it == '\n' || *it == '\r' ||
          *it == '\v' || *it == '\f')
         *it = '-';
   }
   return groupName;
}

void addInitContainer(rstudio::job_launcher::impls::Job* pJob,
                      const std::string sessionType)
{
   rstudio::job_launcher::impls::Mount emptyDirMount;
   emptyDirMount.mountPath = "/usr/lib/rstudio-server";
   emptyDirMount.name = "session-init";
   emptyDirMount.mountSource.type = "emptyDir";
   pJob->mounts.push_back(emptyDirMount);

   rstudio::job_launcher::impls::InitContainer initContainer;
   initContainer.image =
       getServerStringOption(kLauncherSessionsInitContainerImageName) + ":" +
       getServerStringOption(kLauncherSessionsInitContainerImageTag);
   initContainer.name = "session-init";
   initContainer.environment.push_back(
       std::make_pair("PWB_SESSION_TYPE", sessionType));
   rstudio::job_launcher::impls::Mount initContainerMount;
   initContainerMount.mountPath = "/mnt/init";
   initContainerMount.name = "session-init";
   initContainerMount.mountSource.type = "emptyDir";
   initContainer.mounts.push_back(initContainerMount);
   pJob->initContainers.push_back(initContainer);
}

} // anonymous namespace

std::set<std::string> getConfiguredSessionContainerImages()
{
   return s_sessionContainerImages;
}

std::set<std::string> getConfiguredAdhocJobContainerImages()
{
   return s_adhocJobContainerImages;
}

std::vector<MountConfigEntry> getConfiguredMounts() { return s_mounts; }

void getLauncherSessions(
    const std::string& username,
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
      // the job is a session - only do this if fields are specified as empty
      // fields set returns all fields on the job
      fieldsCopy.push_back("tags");
   }

   Error error = launcherClient()->getJobs(
       fieldsCopy,
       statuses,
       {},
       requestUsername,
       [=](const std::vector<rstudio::job_launcher::impls::JobPtr>& jobs)
       {
          json::Array jobsArray;
          for (const rstudio::job_launcher::impls::JobPtr& pJob : jobs)
          {
             // only report the job if it's a session
             auto it = std::find(
                 pJob->tags.begin(), pJob->tags.end(), kLauncherRSessionTag);
             if (it != pJob->tags.end())
                jobsArray.push_back(pJob->toJson());
          }

          onComplete(jobsArray);
       },
       onError);

   if (error)
   {
      onError(error);
      return;
   }
}

void applyConfiguredMounts(JobTypeScope jobScope,
                           WorkbenchScope workbenchScope,
                           rstudio::job_launcher::impls::Job* pJob)
{
   // Look up groups for user submitting the job.
   // Used to filter out host mounts based on group membership.
   std::vector<group::Group> groups;
   auto error = group::userGroups(pJob->user, &groups);
   std::vector<std::string> groupNames;
   if (!error)
   {
      std::transform(groups.begin(),
                     groups.end(),
                     std::back_inserter(groupNames),
                     [](const group::Group& grp) { return grp.name; });
      std::sort(groupNames.begin(), groupNames.end());
   }
   else
   {
      LOG_WARNING_MESSAGE("Unable to retrieve group membership for user " +
                          pJob->user + ": " + error.asString() + ". " +
                          "Any launcher-mounts entry with Groups defined won't "
                          "be configured for this user.");
   }

   for (const auto& mountEntry : s_mounts)
   {
      JobTypeScope mountJobScope = mountEntry.jobScope;
      WorkbenchScope mountWorkbenchScope = mountEntry.workbenchScope;
      const std::string& cluster = mountEntry.cluster;
      const auto& mount = mountEntry.mount;

      // filter mount application based on JobType
      if (jobScope != JobTypeScope::ANY && mountJobScope != JobTypeScope::ANY &&
          jobScope != mountJobScope)
      {
         continue;
      }

      // filter mount application based on WorkbenchType
      if (workbenchScope != WorkbenchScope::ANY &&
          mountWorkbenchScope != WorkbenchScope::ANY &&
          workbenchScope != mountWorkbenchScope)
      {
         continue;
      }

      // filter mount application based on cluster (if applicable)
      if (!cluster.empty() && pJob->cluster != cluster)
         continue;

      // filter mount application based on user/group setting (if applicable)
      if (!mountEntry.groups.empty())
      {
         // Look up which groups should get this mount against groups that the
         // submitting user belongs to. If there's at least one overlap,
         // continue processing this mount. Else skip to the next one. This
         // assumes that both inputs are already sorted. MountEntry ones are
         // sorted when reading from launcher-mounts at startup. Groupname ones
         // are sorted above.
         std::vector<std::string> matchedGroups;
         std::set_intersection(groupNames.begin(),
                               groupNames.end(),
                               mountEntry.groups.begin(),
                               mountEntry.groups.end(),
                               std::back_inserter(matchedGroups));

         if (matchedGroups.empty())
            continue;
      }

      rstudio::job_launcher::impls::Mount copy = mount;
      transformMount(pJob->user, &copy);
      pJob->mounts.push_back(copy);
   }
}

void applyMounts(rstudio::job_launcher::impls::Job* pJob)
{
   for (auto& mount : pJob->mounts)
      transformMount(pJob->user, &mount);
}

void applyConfiguredEnvironment(JobTypeScope jobScope,
                                WorkbenchScope workbenchScope,
                                rstudio::job_launcher::impls::Job* pJob,
                                core::system::Options* pOptions)
{
   for (const auto& environmentEntry : s_environment)
   {
      JobTypeScope envJobScope = environmentEntry.jobScope;
      WorkbenchScope envWorkbenchScope = environmentEntry.workbenchScope;
      const std::string& cluster = environmentEntry.cluster;
      const core::system::Options& environment = environmentEntry.environment;

      // do not apply these environment variables if the job does not match the
      // desired job type
      if (jobScope != JobTypeScope::ANY && envJobScope != JobTypeScope::ANY &&
          jobScope != envJobScope)
      {
         continue;
      }

      // do not apply these environment variables if the job does not match the
      // workbench scope
      if (workbenchScope != WorkbenchScope::ANY &&
          envWorkbenchScope != WorkbenchScope::ANY &&
          workbenchScope != envWorkbenchScope)
      {
         continue;
      }

      // do not apply environment if the cluster does not match
      // empty cluster directive matches all clusters
      if (!cluster.empty() && pJob->cluster != cluster)
         continue;

      for (const auto& env : environment)
      {
         core::system::Option copy = env;
         transformEnvVar(pJob->user, &copy);

         // stamp the environment on both the job and the rsession profile
         // this will make the env var available to both the container and the
         // session process
         pJob->environment.push_back(copy);
         pOptions->push_back(copy);
      }
   }
}

void applyEnvironment(rstudio::job_launcher::impls::Job* pJob)
{
   for (auto& env : pJob->environment)
   {
      transformEnvVar(pJob->user, &env);

      // When a request is sent with the RSTUDIO_R_MODULE environment variable,
      // we need to ensure RSTUDIO_R_MODULE_SCRIPT is set so environment modules
      // work properly
      if (env.first == "RSTUDIO_R_MODULE")
      {
         FilePath shInitScript = getServerPathOption(kServerModulesBinPath);
         FilePath bashInitScript =
             shInitScript.getParent().completeChildPath("bash");
         if (bashInitScript.exists())
         {
            setenv(&pJob->environment,
                   "RSTUDIO_R_MODULE_SCRIPT",
                   bashInitScript.getAbsolutePath());
         }
         else
         {
            setenv(&pJob->environment, "RSTUDIO_R_MODULE_SCRIPT", "~/.bashrc");
         }
      }
   }
}

void applyConfiguredExposedPorts(JobTypeScope jobScope,
                                 WorkbenchScope workbenchScope,
                                 rstudio::job_launcher::impls::Job* pJob)
{
   if (jobScope == JobTypeScope::SESSION)
   {
      // apply hard-coded ports first - these MUST always be present in a
      // containerized session
      pJob->exposedPorts.emplace_back(
          safe_convert::stringTo<int>(kContainerSessionDefaultPort, 8788));
      pJob->exposedPorts.emplace_back(
          safe_convert::stringTo<int>(kSessionProxyDefaultPort, 8789));
   }

   // apply user-defined exposed ports
   for (const auto& portEntry : s_ports)
   {
      JobTypeScope portJobScope = portEntry.jobScope;
      WorkbenchScope portWorkbenchScope = portEntry.workbenchScope;
      const std::string& cluster = portEntry.cluster;
      const ExposedPorts& ports = portEntry.ports;

      // do not apply these ports if the job does not match the desired job type
      if (jobScope != JobTypeScope::ANY && portJobScope != JobTypeScope::ANY &&
          jobScope != portJobScope)
      {
         continue;
      }

      // do not apply these ports if the workbench does not match
      if (workbenchScope != WorkbenchScope::ANY &&
          portWorkbenchScope != WorkbenchScope::ANY &&
          workbenchScope != portWorkbenchScope)
      {
         continue;
      }

      // do not apply these ports if the cluster does not match
      if (!cluster.empty() && pJob->cluster != cluster)
         continue;

      for (const rstudio::job_launcher::impls::ExposedPort& port : ports)
      {
         pJob->exposedPorts.push_back(port);
      }
   }
}

void applyExposedPorts(rstudio::job_launcher::impls::Job* pJob)
{
   // currently no transforms applied to ports
}

Error submitJob(
    const std::string& username,
    rstudio::job_launcher::impls::JobPtr pJob,
    bool applyConfigSettings,
    const boost::shared_ptr<rstudio::job_launcher::client::LauncherClient>&
        launcherClient,
    const rstudio::job_launcher::client::GetJobCompletionHandler& onComplete,
    const http::ErrorHandler& onError)
{
   // transform launcher collections supplied in the Job
   applyMounts(pJob.get());
   applyEnvironment(pJob.get());
   applyExposedPorts(pJob.get());

   if (applyConfigSettings)
   {
      // transform and apply launcher collections from config files
      applyConfiguredMounts(
          JobTypeScope::ADHOC, WorkbenchScope::RSTUDIO, pJob.get());
      core::system::Options options;
      applyConfiguredEnvironment(
          JobTypeScope::ADHOC, WorkbenchScope::RSTUDIO, pJob.get(), &options);
      applyConfiguredExposedPorts(
          JobTypeScope::ADHOC, WorkbenchScope::RSTUDIO, pJob.get());
   }

   return getIsContainerSession(
       launcherClient,
       pJob->container.has_value() ? pJob->container.value().image
                                   : std::string(),
       pJob->cluster,
       username,
       [=](SessionContainerInfo containerInfo)
       {
          // Add the init container if we know the job requires pwb-supervisor
          // -- either because it's an audited job or because the special
          // `pwb-needs-supervisor` tag has been set on the job.
          std::string auditedJobTag = std::string(kAuditedJobTag) + ":true";
          if (getServerBoolOption(kLauncherSessionsAutoUpdate) &&
              containerInfo.supportsInitContainers &&
              (pJob->hasTag(auditedJobTag) ||
               pJob->hasTag("pwb-needs-supervisor") ||
               // callers should use the pwb-needs-components flag if they want the init container to mount job components.
               pJob->hasTag("pwb-needs-components")))
          {
             std::string sessionType = "adhoc";
             addInitContainer(pJob.get(), sessionType);
          }

          return launcherClient->submitJob(
              username, *pJob, onComplete, onError);
       },
       onError);
}

Error submitJob(
    const std::string& username,
    rstudio::job_launcher::impls::JobPtr pJob,
    bool applyConfigSettings,
    const rstudio::job_launcher::client::GetJobCompletionHandler& onComplete,
    const http::ErrorHandler& onError)
{
   return submitJob(username,
                    pJob,
                    applyConfigSettings,
                    launcherClient(),
                    onComplete,
                    onError);
}

void setUrlEnvironmentVariables(const std::string& sessionUrl,
                                const bool isSecureRequest,
                                std::string* pBaseUrl,
                                std::string* pSessionPrefix,
                                std::string* pUrlWithoutPrefix,
                                r_util::SessionLaunchProfile* pProfile)
{
   // add env variables required for Jupyter and VS Code port proxying to
   // profile
   r_util::parseSessionUrl(
       sessionUrl, nullptr, pSessionPrefix, pUrlWithoutPrefix, pBaseUrl);
   std::string protocol = isSecureRequest ? "https" : "http";
   pProfile->config.environment.push_back({kUriSchemeEnvVar, protocol});

   // variables required to form the user's proxied servers URLs
   std::string rsServerUrl =
       boost::algorithm::replace_first_copy(*pUrlWithoutPrefix, *pBaseUrl, "");
   // For job launcher verification, there's no session url provided so avoid
   // this api that crashes in debug mode if rsServerUrl is null
   if (!rsServerUrl.empty())
   {
      std::string rsSessionUrl = *pBaseUrl + *pSessionPrefix;
      std::string rsPortToken = server_core::generateNewPortToken();
      std::string uvicornRootPath;

      server_core::getUvicornRootPathEnvVarValue(
          rsServerUrl, rsSessionUrl, rsPortToken, &uvicornRootPath);

      pProfile->config.environment.push_back(
          {kBaseUrlEnvVar, pBaseUrl->c_str()});
      pProfile->config.environment.push_back({kServerUrlEnvVar, rsServerUrl});
      pProfile->config.environment.push_back({kSessionUrlEnvVar, rsSessionUrl});
      pProfile->config.environment.push_back({kPortTokenEnvVar, rsPortToken});
      pProfile->config.environment.push_back(
          {kUvicornRootPathEnvVar, uvicornRootPath});
   }

   pProfile->config.environment.push_back(
       {kRVersionsJsonFilePathEnvVar,
        server::getServerPathOption(kRVersionsPath).getAbsolutePath()});
   pProfile->config.environment.push_back(
       {kPyVersionsJsonFilePathEnvVar,
        py_versions::rVersionPathToPyVersionPath()});
}

Error setProfile(const std::string& sessionUrl,
                 const std::string& project,
                 const std::string& shortSessionId,
                 const std::string& sessionIdentifier,
                 const core::system::User& user,
                 SessionContainerInfo containerInfo,
                 bool isSecureRequest,
                 const http::Cookie& rpcCookie,
                 r_util::SessionLaunchProfile* pProfile)
{
   bool isJupyter = pProfile->context.scope.isJupyter();
   bool isVSCode = pProfile->context.scope.isVSCode();
   bool isPositron = pProfile->context.scope.isPositron();

   // Set product environment variables
   pProfile->config.environment.push_back(
       {kRstudioProductEnvVar, kProductName});
   pProfile->config.environment.push_back({kPositProductEnvVar, kProductName});

   // Insert the RPC auth cookie into the session's environment variables
   // The auth cookie is tied to the session via Refresh Tokens so that
   // the auth cookie can be refreshed by the session and so all auth
   // cookies for a session can be invalidated when the session ends
   addRpcEnvVars(rpcCookie,
                 pProfile->config.environment);

   // Set the default Python package index for all sessions, if configured.
   // Starting in 2025.04, for new installs we set this to Posit Public Package
   // Manager
   if (std::string indexUrl = getServerStringOption(kSessionPythonIndexUrl);
       !indexUrl.empty())
   {
      pProfile->config.environment.push_back(
          {kPythonPipPackageIndexUrlEnvVar, indexUrl});
      pProfile->config.environment.push_back(
          {kPythonUvPackageIndexUrlEnvVar, indexUrl});
   }

   if (isSessionSslEnabled(pProfile->context.scope.isVSCode()))
   {
      if (useSessionSslAutoCert())
      {
         std::string sessionSslCert, sessionSslCertKey;

         // Generate an SSL certificate with a fixed common name since we do not
         // know which ip-address will be in the endpoint until the job has
         // started. We'll verify the cert using this common name instead.
         Error error = core::system::crypto::generateRsaCertAndKeyPair(
             kServerSessionSslCertCommonName,
             sessionSslCert,
             sessionSslCertKey);
         if (error)
         {
            error.addProperty(
                "description",
                "Unable to generate session-ssl keys for new session");
            error.addProperty("username", pProfile->context.username);
            return error;
         }
         else
         {
            // Need to pass the session cert and key to the session via the
            // environment
            pProfile->config.environment.push_back(
                std::make_pair(kSessionSslCertEnvVar, sessionSslCert));
            pProfile->config.environment.push_back(
                std::make_pair(kSessionSslCertKeyEnvVar, sessionSslCertKey));
         }
      }
      else
      {
         pProfile->config.environment.push_back(
             std::make_pair(kSessionSslCertPathEnvVar,
                            getServerStringOption(kSessionSslCertPath)));
         pProfile->config.environment.push_back(
             std::make_pair(kSessionSslCertKeyPathEnvVar,
                            getServerStringOption(kSessionSslCertKeyPath)));
      }
   }

   if (getServerBoolOption(kSessionUseFileStorage) == false)
   {
      pProfile->config.environment.emplace_back(
         kSessionRpcStorageEnvVar,
         "1"
      );
   }

   if (isJupyter)
   {
      pProfile->executablePath = jupyter::options().jupyterSessionPath();

      // get configured arguments
      core::system::Options args = pProfile->context.scope.isJupyterLab()
                                       ? jupyter::labOptions()
                                       : jupyter::notebookOptions();

      // if running a container session, we need to bind to a specific port
      if (!containerInfo.useHostPorts)
         args.push_back(
             {"--port=" kContainerSessionDefaultPort, std::string()});

      // set the base URL argument so that Jupyter URLs are proxied correctly
      // otherwise, they are served from the root / path, which is incorrect
      std::string baseUrlStr, sessionPrefix, urlWithoutPrefix;
      setUrlEnvironmentVariables(sessionUrl,
                                 isSecureRequest,
                                 &baseUrlStr,
                                 &sessionPrefix,
                                 &urlWithoutPrefix,
                                 pProfile);
      std::string jupyterBaseUrl = baseUrlStr + sessionPrefix;

      if (pProfile->context.scope.isJupyterNotebook())
      {
         // Jupyter Notebook 6.2.0+ SHOULD respect ServerApp.base_url, and using
         // NotebookApp.base_url generates a warning - HOWEVER, this DOES NOT
         // WORK so we are forced to continue using the old configuration
         // parameter Jupyter Notebook 7+ requires using ServerApp.base_url
         std::string param =
             jupyter::notebookVersion() >= jupyter::JupyterVersion(7, 0, 0)
                 ? "--ServerApp.base_url="
                 : "--NotebookApp.base_url=";
         args.push_back({param + jupyterBaseUrl, std::string()});
      }
      else
      {
         std::string param =
             jupyter::labVersion() >= jupyter::JupyterVersion(3, 0, 0)
                 ? "--ServerApp.base_url="
                 : "--LabApp.base_url=";
         args.push_back({param + jupyterBaseUrl, std::string()});
      }

      // set the timeout arguments to automatically cull unused sessions
      if (jupyter::options().sessionCullMinutes() > 0)
      {
         // similar to base_url above, shutdown_no_activity_timeout has moved to
         // ServerApp, but Jupyter Notebooks aren't properly forwarding the
         // configuration parameter, so we have to use the old one
         std::string shutdownSecondsStr = safe_convert::numberToString(
             jupyter::options().sessionShutdownMinutes() * 60);
         args.push_back({"--NotebookApp.shutdown_no_activity_timeout=" +
                             shutdownSecondsStr,
                         std::string()});

         // same deal - setting this as ServerApp.shutdown_no_activity_timeout
         // doesn't work!
         if (pProfile->context.scope.isJupyterLab())
            args.push_back(
                {"--LabApp.shutdown_no_activity_timeout=" + shutdownSecondsStr,
                 std::string()});

         args.push_back(
             {"--MappingKernelManager.cull_interval=60", std::string()});

         std::string cullConnectedStr =
             jupyter::options().sessionCullConnected() ? "True" : "False";
         args.push_back(
             {"--MappingKernelManager.cull_connected=" + cullConnectedStr,
              std::string()});

         std::string cullSecondsStr = safe_convert::numberToString(
             jupyter::options().sessionCullMinutes() * 60);
         args.push_back(
             {"--MappingKernelManager.cull_idle_timeout=" + cullSecondsStr,
              std::string()});
      }

      pProfile->config.args = args;

      // Identify to Databricks that requests are coming from Jupyter on
      // Workbench, not RStudio (the default) -- but only when there is no
      // global user-agent set for all sessions.
      if (system::getenv("SPARK_CONNECT_USER_AGENT").empty())
      {
         pProfile->config.environment.push_back(std::make_pair(
             "SPARK_CONNECT_USER_AGENT", "posit-workbench-jupyter"));
      }

      // Identify to Snowflake that requests are coming from Jupyter on
      // Workbench
      pProfile->config.environment.push_back(
          std::make_pair("SF_PARTNER", "posit_workbench_jupyter"));
      return Success();
   }

   if (isVSCode)
   {
      pProfile->executablePath = vscode::options().vscodeSessionPath();

      core::system::Options args = vscode::vscodeOptions();

      // if running a container session, we need to bind to a specific port
      if (!containerInfo.useHostPorts)
         args.push_back(
             {"--port=" kContainerSessionDefaultPort, std::string()});
      else
         args.push_back({"--port=0", std::string()});

      std::string userDataDir = vscode::options().userDataDir();
      if (!userDataDir.empty())
      {
         // we pass the user data dir as --user-data-dir <dir> instead of
         // --user-data-dir=<dir> so that ~ can properly be resolved by bash
         // when launching the session
         args.push_back({"--user-data-dir", std::string()});
         args.push_back({userDataDir, std::string()});
      }

      std::string baseUrl, sessionPrefix, urlWithoutPrefix;
      setUrlEnvironmentVariables(sessionUrl,
                                 isSecureRequest,
                                 &baseUrl,
                                 &sessionPrefix,
                                 &urlWithoutPrefix,
                                 pProfile);

      // set home so that the 'Go Home' button navigates back to RStudio's
      // homepage
      std::string homeUrl =
          baseUrl + rstudio::session::workspaces::workspacesHomeUrlPath();
      pProfile->config.environment.push_back({kHomeUrlEnvVar, homeUrl});

      if (!vscode::codeServerVersion().isPWBCodeServer())
      {
         if (vscode::codeServerVersion() >=
                 vscode::CodeServerVersion(3, 8, 0) &&
             vscode::codeServerVersion() < vscode::CodeServerVersion(3, 9, 2))
         {
            args.push_back({"--home=" + homeUrl, std::string()});
         }
         else if (vscode::codeServerVersion() >=
                  vscode::CodeServerVersion(4, 8, 2))
         {
            // disable Code Server's Get Started page override introduced
            // in 4.8.2
            args.push_back(
                {"--disable-getting-started-override", std::string()});
         }

         // disable automatic update prompt - due to versioning, the flag to use
         // is different depending on the version of code-server. note that
         // versions 3.3.0 - 3.7.3 had no update disable flag at all!
         std::string disableUpdateSwitch =
             vscode::CodeServerVersion().disableUpdateSwitch();
         if (!disableUpdateSwitch.empty())
            args.push_back({disableUpdateSwitch, std::string()});

         // disable telemetry
         args.push_back({"--disable-telemetry", std::string()});
      }
      else
      {
         args.push_back({"--telemetry-level", std::string()});
         args.push_back({"off", std::string()});
      }

      // disable file upload/download if supported and configured
      bool disableFileDownloadUploadSupported =
          vscode::codeServerVersion().isPWBCodeServer() ||
          vscode::CodeServerVersion() >= vscode::CodeServerVersion(4, 20, 0);
      if (!vscode::options().allowFileDownloads())
      {
         if (disableFileDownloadUploadSupported)
         {
            LOG_INFO_MESSAGE("Disabling file downloads for vscode session");
            args.push_back({"--disable-file-downloads", std::string()});
         }
         else
            LOG_WARNING_MESSAGE(
                "allow-file-downloads=0 configured in vscode.conf, "
                "but is not supported for code-server v" +
                vscode::codeServerVersion().toStr() +
                ". Upgrade to a supported code-server or remove the "
                "allow-file-downloads=0 "
                "option in vscode.conf to remove this warning.");
      }
      if (!vscode::options().allowFileUploads())
      {
         if (disableFileDownloadUploadSupported)
         {
            LOG_INFO_MESSAGE("Disabling file uploads for vscode session");
            args.push_back({"--disable-file-uploads", std::string()});
         }
         else
            LOG_WARNING_MESSAGE(
                "allow-file-uploads=0 configured in vscode.conf, "
                "but is not supported for code-server v" +
                vscode::codeServerVersion().toStr() +
                ". Upgrade to a supported code-server or remove the "
                "allow-file-uploads=0 "
                "option in vscode.conf to remove this warning.");
      }

      pProfile->config.environment.push_back(std::make_pair(
          kVSCodeIdleTimeoutEnvVar,
          std::to_string(vscode::options().sessionTimeoutKillHours())));

      if (!vscode::globalExtensionsDir().isEmpty())
      {
         // Disable the extensions marketplace if the user doesn't have write
         // access to the directory
         bool writeable = false;
         Error error = vscode::testExtensionsDirWriteability(user, writeable);
         if (error)
            LOG_ERROR(error);
         if (!writeable)
         {
            if (!vscode::codeServerVersion().isPWBCodeServer() &&
                vscode::codeServerVersion() <
                    vscode::CodeServerVersion(4, 0, 0))
            {
               pProfile->config.environment.push_back(
                   {kCodeServerServiceUrlEnvVar, "-"});
               pProfile->config.environment.push_back(
                   {kCodeServerItemUrlEnvVar, "-"});
            }
            else
            {
               pProfile->config.environment.push_back(
                   {kCodeServerExtensionsGallaryEnvVar,
                    "{\"serviceUrl\": \"\"}"});
            }
         }
      }
      else if (!options().verifyInstallation())
      {
         // This tells vscode-session-run to install extensions from
         // vscode.extensions.conf if it exists
         pProfile->config.environment.push_back(
             {kVSCodeUserExtensionConfigEnvVar, "1"});
      }

      std::string password;
      Error error = code_server::sessionPassword(
          sessionIdentifier, pProfile->context.username, &password);
      if (error)
         LOG_ERROR(error);

      // use this option to provide the password, then later set vscode-tkn
      // cookie
      args.push_back({"--connection-token", std::string()});
      args.push_back({password, std::string()});

      pProfile->config.args = args;

      // Identify to Databricks that requests are coming from VSCode on
      // Workbench, not RStudio (the default) -- but only when there is no
      // global user-agent set for all sessions.
      if (system::getenv("SPARK_CONNECT_USER_AGENT").empty())
      {
         pProfile->config.environment.push_back(std::make_pair(
             "SPARK_CONNECT_USER_AGENT", "posit-workbench-vscode"));
      }

      // Identify to Snowflake that requests are coming from VSCode on
      // Workbench.
      pProfile->config.environment.push_back(
          std::make_pair("SF_PARTNER", "posit_workbench_vscode"));

      return Success();
   }

   if (isPositron)
   {
      pProfile->executablePath = positron::options().positronSessionPath();

      core::system::Options args = positron::positronOptions();

      // if running a container session, we need to bind to a specific port
      if (!containerInfo.useHostPorts)
         args.push_back(
             {"--port=" kContainerSessionDefaultPort, std::string()});
      else
         args.push_back({"--port=0", std::string()});

      std::string userDataDir = positron::options().userDataDir();
      if (!userDataDir.empty())
      {
         // we pass the user data dir as --user-data-dir <dir> instead of
         // --user-data-dir=<dir> so that ~ can properly be resolved by bash
         // when launching the session
         args.push_back({"--user-data-dir", std::string()});
         args.push_back({userDataDir, std::string()});
      }

      // Positron needs VSCode's user-data-dir for the Settings Import feature
      std::string vsCodeUserDataDir = vscode::options().userDataDir();
      if (!vsCodeUserDataDir.empty())
      {
         pProfile->config.environment.push_back({kVSCodeUserDataDirEnvVar, vsCodeUserDataDir});
      }

      std::string baseUrl, sessionPrefix, urlWithoutPrefix;
      setUrlEnvironmentVariables(sessionUrl,
                                 isSecureRequest,
                                 &baseUrl,
                                 &sessionPrefix,
                                 &urlWithoutPrefix,
                                 pProfile);

      // Positron only sets this variable inside terminals, so we set it for use
      // by the Workbench VS Code extension
      pProfile->config.environment.push_back({kPositronEnvVar, "1"});

      // set home so that the 'Go Home' button navigates back to RStudio's
      // homepage
      std::string homeUrl =
          baseUrl + rstudio::session::workspaces::workspacesHomeUrlPath();
      pProfile->config.environment.push_back({kHomeUrlEnvVar, homeUrl});

      // disable telemetry
      args.push_back({"--telemetry-level", std::string()});
      args.push_back({"off", std::string()});

      // disable file upload/download if supported and configured
      if (!positron::options().allowFileDownloads())
      {
         LOG_INFO_MESSAGE("Disabling file downloads for Positron session");
         args.push_back({"--disable-file-downloads", std::string()});
      }
      if (!vscode::options().allowFileUploads())
      {
         LOG_INFO_MESSAGE("Disabling file uploads for Positron session");
         args.push_back({"--disable-file-uploads", std::string()});
      }

      pProfile->config.environment.push_back(std::make_pair(
          kPositronIdleTimeoutEnvVar,
          std::to_string(positron::options().sessionTimeoutKillHours())));

      // disable the extensions marketplace if the user doesn't have write
      // access to the directory
      if (!positron::globalExtensionsDir().isEmpty())
      {
         bool writeable = false;
         Error error = positron::testExtensionDirWriteability(user, writeable);
         if (error)
            LOG_ERROR(error);
         if (!writeable)
         {
            pProfile->config.environment.push_back(
                {kCodeServerExtensionsGallaryEnvVar, "{\"serviceUrl\": \"\"}"});
         }
      }

      std::string password;
      Error error = code_server::sessionPassword(
          sessionIdentifier, pProfile->context.username, &password);
      if (error)
         LOG_ERROR(error);

      std::string licenseKey;
      error = positron::getLicenseKey(password, &licenseKey);
      if (error)
         LOG_ERROR(error);
      else
      {
         args.push_back({"--connection-token", password});
         pProfile->config.environment.push_back(
             {kPositronLicenseKeyEnvVar, licenseKey});
      }

      pProfile->config.args = args;

      if (!options().verifyInstallation())
      {
         // This tells positron-session-run to install extensions from
         // positron.extensions.conf if it exists
         pProfile->config.environment.push_back(
             {kPositronUserExtensionConfigEnvVar, "1"});
      }

      pProfile->config.environment.push_back(
          {kPositronBaseUrlEnvVar, baseUrl + sessionPrefix});

      // Identify to Databricks that requests are coming from Positron on
      // Workbench, not RStudio (the default) -- but only when there is no
      // global user-agent set for all sessions.
      if (system::getenv("SPARK_CONNECT_USER_AGENT").empty())
      {
         pProfile->config.environment.push_back(std::make_pair(
             "SPARK_CONNECT_USER_AGENT", "posit-workbench-positron"));
      }
      // Identify to Snowflake that requests are coming from Positron on
      // Workbench.
      pProfile->config.environment.push_back(
          std::make_pair("SF_PARTNER", "posit_workbench_positron"));

      return Success();
   }

   // add the public key to the launcher executable environment
   // this will be forwarded to rsession when it is launched, which will allow
   // it to verify incoming connections/messages to ensure they are from rserver
   // and are on behalf of the user that actually owns the session
   pProfile->config.environment.push_back({kRStudioSigningKey, s_publicKey});

   // remove rpc key as we want to keep it secret from users (use the auth
   // cookie instead)
   core::system::unsetenv(&pProfile->config.environment,
                          kServerRpcSecretEnvVar);

   // remove monitor secret as we will use auth cookie instead (like session
   // rpcs)
   core::system::unsetenv(&pProfile->config.environment,
                          kMonitorSharedSecretEnvVar);

   bool callbackAddressDisabled =
       getServerStringOption(kLauncherSessionsCallbackAddress).empty();

   if (containerInfo.isContainerSession)
   {
      bool runContainerAsRoot =
          getServerBoolOption(kLauncherSessionsContainerRunAsRoot);
      if (runContainerAsRoot)
      {
         // if running as root, ensure the minimum user ID is set to 0
         core::system::setenv(
             &pProfile->config.environment, "RSTUDIO_MINIMUM_USER_ID", "0");
      }
   }

   // turn on session proxy so random port traffic (such as shiny apps) work
   // correctly
   pProfile->config.args.push_back({"--" kSessionProxyEnabled, "1"});

   if (!containerInfo.useHostPorts)
   {
      // the rsession to bind to known ports so we can expose them specifically
      pProfile->config.args.push_back(
          {"--" kWwwPortSessionOption, kContainerSessionDefaultPort});
      pProfile->config.args.push_back(
          {"--" kSessionProxyPort, kSessionProxyDefaultPort});
   }
   else
   {
      // tell rsession to bind on random ports (since we know the port space is
      // shared)
      pProfile->config.args.push_back({"--" kWwwPortSessionOption, "0"});
      pProfile->config.args.push_back({"--" kSessionProxyPort, "0"});
   }

   if (!callbackAddressDisabled)
   {
      pProfile->config.args.push_back(
          {"--" kRServerAddress,
           options().getOverlayOption(kLauncherSessionsCallbackAddress)});
      pProfile->config.args.push_back(
          {"--" kRServerTcpPort, options().wwwPort()});
      pProfile->config.args.push_back(
          {"--" kRServerVerifySslCerts,
           options().getOverlayOption(
               kLauncherSessionsCallbackVerifySslCerts)});
      pProfile->config.args.push_back(
          {"--" kRServerConnectionTimeout,
           options().getOverlayOption(kLauncherSessionsCallbackTimeout)});
   }

   // Set up a Workbench-managed Git configuration.
   Error error;
   if (gatekeeper::isFeatureAllowed(core::gatekeeper::DelegatedCredentials,
                                    &error))
   {
      system::setenv(&pProfile->config.environment,
                     "GIT_CONFIG_SYSTEM",
                     "/tmp/" + user.getUsername() +
                         "/posit-workbench/gitconfig");
   }

   // set file locking to distributed mode - this is necessary for the session
   // file locks to play nicely in a distributed manner (it is important for the
   // session to not treat pids as reliable indicators of liveness of OTHER
   // sessions - see LinkBasedFileLock)
   core::system::setenv(
       &pProfile->config.environment, kRStudioDistributedLockingEnabled, "1");

   return Success();
}

void constructJob(const std::string& sessionUrl,
                  const std::string& project,
                  const std::string& shortSessionId,
                  const std::string& sessionIdentifier,
                  const r_util::SessionLaunchProfile& profile,
                  const std::vector<std::string>& args,
                  const LaunchParameters& launchParams,
                  SessionContainerInfo containerInfo,
                  const core::system::User& user,
                  std::string& jobUuid,
                  rstudio::job_launcher::impls::Job* pJob)
{
   bool isJupyter = profile.context.scope.isJupyter();
   bool isVSCode = profile.context.scope.isVSCode();
   bool isPositron = profile.context.scope.isPositron();
   WorkbenchScope workbenchScope =
       workbenchScopeFromSessionScope(profile.context.scope);

   // create default job name; we embed a lot of metadata here to make it easy
   // to find the job on the back-end (the user-facing job name is stored in a
   // tag)
   std::string name("Session " + sessionIdentifier + " (" +
                    profile.context.username + ")");
   if (!launchParams.name().empty())
      name += " - " + launchParams.name();

   pJob->name = name;

   pJob->tags = {sessionIdentifier,
                 project,
                 shortSessionId,
                 kLauncherRSessionTag,
                 kLauncherRSessionNameTag ":" + launchParams.name(),
                 kSessionIdTag ":" + sessionIdentifier,
                 kPwbJobUuidTag ":" + jobUuid};

   pJob->user = profile.context.username;
   pJob->exe = getServerStringOption(kLauncherPath);
   pJob->args = args;

   if (isJupyter)
   {
      pJob->tags.push_back(kLauncherJupyterSessionTag);
      pJob->workingDirectory = user.getHomePath().getAbsolutePath();

      // Jupyter sessions require a tag in their URL:
      // - "/notebooks/" for Notebook < 7.0.0
      // - "/tree/" for Notebook >= 7.0.0
      // - "/lab/tree/" for JupyterLab
      std::string notebookUrl =
          profile.context.scope.isJupyterNotebook()
              ? (jupyter::notebookVersion() >= jupyter::JupyterVersion(7, 0, 0)
                     ? "/tree/"
                     : "/notebooks/")
              : "/lab/tree/";
      size_t pos = sessionUrl.find(notebookUrl);
      if (pos != std::string::npos)
      {
         std::string notebookName = sessionUrl.substr(pos + notebookUrl.size());
         pJob->tags.push_back(kLauncherJupyterNotebookTag ":" + notebookName);
      }

      std::string execCommand = jupyter::options().jupyterExe();
      if (execCommand != "")
      {
         pJob->args.push_back("--" kLauncherEditorExecPath);
         pJob->args.push_back(execCommand);
      }
   }
   else if (isVSCode)
   {
      pJob->tags.push_back(kLauncherVSCodeSessionTag);
      pJob->workingDirectory = user.getHomePath().getAbsolutePath();

      std::string execCommand = vscode::options().exe();
      if (execCommand != "")
      {
         pJob->args.push_back("--" kLauncherEditorExecPath);
         pJob->args.push_back(execCommand);
      }
   }
   else if (isPositron)
   {
      pJob->tags.push_back(kLauncherPositronSessionTag);
      pJob->workingDirectory = user.getHomePath().getAbsolutePath();

      std::string execCommand = positron::getExe();
      if (!execCommand.empty())
      {
         pJob->args.push_back("--" kLauncherEditorExecPath);
         pJob->args.push_back(execCommand);
      }
   }
   else
   {
      pJob->tags.push_back(kLauncherRSessionTag);
      pJob->workingDirectory = user.getHomePath().getAbsolutePath();
   }

   // Set the session storage type
   pJob->args.push_back("--session-use-file-storage");
   pJob->args.push_back(options().sessionUseFileStorage() ? "1" : "0");

   // copy user-specified parameters
   std::string cluster = launchParams.cluster();
   pJob->cluster = cluster;

   // For local launcher, with pam, set the pam-profile in the job config, with
   // the optional password encrypted. Although rserver-launcher also can run
   // the PamSession in the local launcher case, privs have been dropped at that
   // point and they are needed for some PAM steps, like auth with rootok,
   // mounting a file system. This must match the condition in
   // getJobLauncherArgs that removes the pam options to rserver-launcher.
   if (usePamSessions() && rpc::isLocalClusterName(cluster))
   {
      using namespace rstudio::job_launcher::impls; // for JobConfig
      pJob->config.push_back(
          JobConfig("pamProfile",
                    std::string(),
                    server::getServerStringOption(kAuthPamSessionsProfile)));

      if (!profile.password.empty() && passwordManager().isActive())
      {
         std::string iv;
         std::string encryptedPassword;
         core::system::crypto::encryptAndBase64Encode(
             profile.password,
             core::http::secure_cookie::getKey(),
             iv,
             encryptedPassword);

         pJob->config.push_back(
             JobConfig("encryptedPassword", std::string(), encryptedPassword));
         pJob->config.push_back(
             JobConfig("initializationVector", std::string(), iv));
      }
   }

   // set limits and constraints if defined (otherwise leave undefined)
   if (!launchParams.constraints().empty())
      pJob->placementConstraints = launchParams.constraints();
   if (!launchParams.limits().empty())
      pJob->resourceLimits = launchParams.limits();

   // set the queues if defined
   if (!launchParams.queues().empty())
      pJob->queues = launchParams.queues();

   // set resource profile if defined
   if (!launchParams.resourceProfile().empty())
   {
      pJob->resourceProfile = launchParams.resourceProfile();
   }

   // enable stderr logging so any logs are available in the job output
   pJob->args.push_back("--log-stderr");

   if (containerInfo.isContainerSession)
   {
      if (getServerBoolOption(kLauncherSessionsCreateContainerUser))
      {
         // create user within the container with the same uid and gid
         // as seen by this process
         std::string uid = safe_convert::numberToString(user.getUserId());

         GidType gidInt = user.getGroupId();
         std::string gid = safe_convert::numberToString(gidInt);

         pJob->args.push_back("--" kLauncherCreateContainerUser);
         pJob->args.push_back("1");

         pJob->args.push_back("--" kLauncherContainerUserUid);
         pJob->args.push_back(uid);

         pJob->args.push_back("--" kLauncherContainerGroupGid);
         pJob->args.push_back(gid);

         // add supplemental groups if requested
         if (getServerBoolOption(kLauncherSessionsContainerForwardGroups))
         {
            std::vector<group::Group> groups;
            Error error = group::userGroups(user.getUsername(), &groups);
            if (error)
            {
               // could not get user's supplemental groups - we do not consider
               // this a hard error since these are generally not critical, so
               // just log it
               error.addProperty("description",
                                 "Failed to list groups for user: " +
                                     user.getUsername());
               LOG_ERROR(error);
            }
            else if (groups.size() > 0)
            {
               pJob->args.push_back("--" kLauncherContainerUserGroups);

               std::ostringstream idsOut;

               bool first = true;
               for (const group::Group& group : groups)
               {
                  if (group.groupId != gidInt)
                  {
                     if (group.groupId != 0)
                     {
                        if (!first)
                           idsOut << std::string(",");
                        else
                           first = false;

                        std::string unixGroupName =
                            convertToUnixGroupName(group.name, group.groupId);
                        if (unixGroupName != group.name)
                           LOG_DEBUG_MESSAGE(
                               "Converted group: " + group.name +
                               " to unix group name: " + unixGroupName);

                        idsOut
                            << unixGroupName + "=" +
                                   safe_convert::numberToString(group.groupId);
                     }
                  }
               }
               pJob->args.push_back(idsOut.str());
            }
         }

         // create the user's home directory at the same location it is
         // seen as by this process - if for some reason it is not set, we
         // default to the old hardcoded /home path
         std::string homePath = user.getHomePath().getAbsolutePath();
         if (homePath.empty())
            homePath = "/home/" + user.getUsername();
         pJob->args.push_back("--" kLauncherContainerUserHomeDir);
         pJob->args.push_back(homePath);

         // specify the user's default login shell - default to regular
         // /bin/sh if not specified
         std::string shell = user.getShell();
         if (shell.empty())
            shell = "/bin/sh";
         pJob->args.push_back("--" kLauncherContainerUserShell);
         pJob->args.push_back(shell);
      }

      std::string containerImage = launchParams.containerImage();

      // build container information
      rstudio::job_launcher::impls::Container container;

      if (!containerImage.empty())
         container.image = containerImage;

      bool runContainerAsRoot =
          getServerBoolOption(kLauncherSessionsContainerRunAsRoot);
      bool createContainerUser =
          getServerBoolOption(kLauncherSessionsCreateContainerUser);

      if (!runContainerAsRoot && !createContainerUser)
      {
         // only start as non-root user if we were told not to run as root
         // and that we should not create the container user
         // if creating the container user, we need root privilege to do so
         container.runAsUserId = user.getUserId();
         container.runAsGroupId = user.getGroupId();

         // add supplemental groups if requested
         if (getServerBoolOption(kLauncherSessionsContainerForwardGroups))
         {
            std::vector<group::Group> groups;
            Error error = group::userGroups(user.getUsername(), &groups);
            if (error)
            {
               // could not get user's supplemental groups - we do not consider
               // this a hard error since these are generally not critical, so
               // just log it
               LOG_ERROR_MESSAGE(
                   "Cannot get user's supplemental groups for user " +
                   user.getUsername());
               LOG_ERROR(error);
            }
            else
            {
               for (const group::Group& group : groups)
                  container.supplementalGroupIds.push_back(group.groupId);
            }
         }
      }

      pJob->container = container;

      if (!isJupyter && !isVSCode)
         replaceArg("--" kServerProjectSharing, "0", &pJob->args);

      if (!containerInfo.useHostPorts)
         applyConfiguredExposedPorts(
             JobTypeScope::SESSION, workbenchScope, pJob);

      if (getServerBoolOption(kLauncherSessionsAutoUpdate) &&
          containerInfo.supportsInitContainers)
      {
         pJob->exe = getServerStringOption(kPwbSupervisorPath);
         std::string sessionType = "";
         if (isJupyter)
            sessionType = "jupyter";
         else if (isVSCode)
            sessionType = "vscode";
         else if (isPositron)
            sessionType = "positron";
         else
            sessionType = "rstudio";

         addInitContainer(pJob, sessionType);
      }
   }

   if (getServerBoolOption(kLauncherSessionsForwardEnvironment) &&
       // For backwards compatibility with
       // launcher-sessions-forward-container-environment=0.
       (!containerInfo.isContainerSession ||
        getServerBoolOption(kLauncherSessionsForwardContainerEnvironment)))
   {
      pJob->args.push_back("--" kLauncherForwardEnvironment);
      pJob->args.push_back("1");
   }

   if (!isJupyter && !isVSCode)
   {
      // set special r versions path env var so multiple r versions can be
      // resolved in rserver-launcher
      pJob->environment.push_back(std::make_pair(
          kRStudioRVersionsPath,
          server::getServerPathOption(kRVersionsPath).getAbsolutePath()));

      // set auth minimum user id - needed by session project initialization in
      // rserver-launcher to properly obfuscate user id
      pJob->environment.push_back(std::make_pair(
          kRStudioMinimumUserId,
          safe_convert::numberToString(options().authMinimumUserId())));
   }

   if (isSessionSslEnabled(profile.context.scope.isVSCode()) &&
       useSessionSslAutoCert())
   {
      for (core::system::Options::const_iterator it =
               profile.config.environment.begin();
           it != profile.config.environment.end();
           ++it)
      {
         if (it->first == kSessionSslCertEnvVar)
         {
            pJob->environment.push_back(
                std::make_pair(kSessionSslCertEnvVar, it->second));
            break;
         }
      }
   }

   // Support for injecting AWS web identities into RStudio Pro and VS Code
   // sessions.
   if (!launchParams.awsRoleArn().empty() && !isJupyter)
   {
      // Enforce that this user actually has access to this role.
      json::Object identity;
      bool exists;
      Error error = openid_auth::awsWebIdentity(
          profile.context.username, &identity, &exists);
      if (error)
      {
         // Fail closed.
         LOG_ERROR(error);
      }
      else
      {
         std::string roleSessionName;
         json::readObject(identity, "role_session_name", roleSessionName);
         pJob->args.push_back("--aws-role-session-name");
         pJob->args.push_back(roleSessionName);

         std::vector<std::string> roleArns;
         json::readObject(identity, "role_arns", roleArns);
         if (std::find(roleArns.begin(),
                       roleArns.end(),
                       launchParams.awsRoleArn()) != roleArns.end())
         {
            pJob->args.push_back("--aws-role-arn");
            pJob->args.push_back(launchParams.awsRoleArn());
         }
         else
         {
            LOG_WARNING_MESSAGE("Denying access to role '" +
                                launchParams.awsRoleArn() + "' for user " +
                                profile.context.username +
                                " when launching session");
         }
      }
   }

   // Ensure that the RS_PORT_TOKEN environment variable (if set) is also
   // written into the job's environment variables as we rely on looking it up
   // when proxying Jupyter and VS Code content.
   for (const auto& it : profile.config.environment)
   {
      if (it.first == kPortTokenEnvVar)
      {
         pJob->environment.push_back(std::make_pair(it.first, it.second));
         break;
      }
   }

   // Support for setting the Databricks instance for RStudio Pro and VS Code
   // sessions.
   if (!launchParams.databricksInstance().empty() && !isJupyter)
   {
      pJob->args.push_back("--databricks-instance");
      pJob->args.push_back(launchParams.databricksInstance());
   }

   // Support for setting the Snowflake account for RStudio Pro and VS Code
   // sessions.
   if (!launchParams.snowflakeAccount().empty() && !isJupyter)
   {
      pJob->args.push_back("--snowflake-account");
      pJob->args.push_back(launchParams.snowflakeAccount());
      pJob->args.push_back("--snowflake-role");
      pJob->args.push_back(launchParams.snowflakeRole());
   }

   // Some auth-related features write credential files into a "runtime"
   // directory.
   pJob->args.push_back("--runtime-dir");
   pJob->args.push_back("/tmp/" + user.getUsername() + "/posit-workbench");

   // forward the encryption version environment variables
   core::system::crypto::encryption::forwardEncryptionEnvVars(
       &pJob->environment);

   // forward any XDG environment variables
   core::system::xdg::forwardXdgEnvVars(&pJob->environment);
   log::forwardLogOptionsEnvVars(&pJob->environment);

   env_vars::forwardHttpProxyVars(&pJob->environment);
}

Error launchSession(
    r_util::SessionLaunchProfile profile,
    const std::vector<std::string>& args,
    const LaunchParameters& launchParams,
    const std::string& sessionUrl,
    const boost::shared_ptr<rstudio::job_launcher::client::LauncherClient>&
        launcherClient,
    const http::ResponseHandler& responseHandler,
    const http::ErrorHandler& errorHandler,
    const bool isSecureRequest)
{
   // get user details
   core::system::User user;
   Error error =
       core::system::getUserFromUsername(profile.context.username, user);
   if (error)
      return error;

   // determine if this session is containerized
   return getIsContainerSession(
      launcherClient,
      launchParams.containerImage(),
      launchParams.cluster(),
      profile.context.username,
      [=](SessionContainerInfo containerInfo) mutable
      {
         std::string project = http::util::urlEncode(profile.context.scope.projectId().asString());
         std::string shortSessionId = profile.context.scope.id();
         std::string sessionIdentifier = project + profile.context.scope.id();

         // Just in case we are resuming a session, make sure the old endpoint
         // ssl, and proxy port caches are removed first
         removeSessionCaches(sessionIdentifier, profile.context.username);

         // Keep 365 day validity for now. Lower to 1 hour when sessions can refresh the cookie
         // Note: Jupyter doesn't use this cookie, but user code potentially could. Consider leaving at 365 (or a more reasonable 7 days?) for Jupyter? The token can be revoked when the session ends.
         std::string jobUuid = core::system::generateUuid();
         http::Cookie rpcCookie = session::rpc_refresh::sessionRefreshTokenManager().createRpcCookie(profile.context.username, jobUuid, boost::posix_time::time_duration(365 * 24, 0, 0, 0));
         Error profileError = setProfile(sessionUrl,
                                       project,
                                       shortSessionId,
                                       sessionIdentifier,
                                       user,
                                       containerInfo,
                                       isSecureRequest,
                                       rpcCookie,
                                       &profile);
         if (profileError)
         {
            errorHandler(profileError);
            return;
         }

         rstudio::job_launcher::impls::Job job;
         constructJob(sessionUrl,
                     project,
                     shortSessionId,
                     sessionIdentifier,
                     profile,
                     args,
                     launchParams,
                     containerInfo,
                     user,
                     jobUuid,
                     &job);

         WorkbenchScope workbenchScope =
            workbenchScopeFromSessionScope(profile.context.scope);
         applyConfiguredMounts(JobTypeScope::SESSION, workbenchScope, &job);
         applyConfiguredEnvironment(JobTypeScope::SESSION,
                                    workbenchScope,
                                    &job,
                                    &profile.config.environment);

         if (!profile.password.empty() && passwordManager().isActive())
         {
            std::string encryptedPassword;
            Error error = r_util::encryptProfilePassword(profile, &encryptedPassword);
            if (error)
            {
               // could not encrypt, clear the password on error to not send
               // the plain text
               profile.password = "";
               profile.encryptionKey = "";
               LOG_ERROR(error);
            }
            else
            {
               std::string passwordId = profile.context.username + profile.context.scope.id();

               // load balancing - make use password available for all nodes
               // each individual session has one key, so the username is not
               // sufficient to find the key. Also the username by itself is
               // reserved for the actual user password
               pam_auth::overlay::onUserPasswordAvailable(passwordId,
                                                         encryptedPassword);
            }
         }

         // Insert the refresh token into the profile
         // We store it in the database and associate it with this session
         // just before we submit it to the job launcher below
         auto token = session::rpc_refresh::sessionRefreshTokenManager().allocateToken(profile.context.username, jobUuid, profile.context.scope.sessionId());
         if (!token)
         {
            error = token.error();
            error.addProperty("description", "Failed to create session token for User: " + profile.context.username + " Session: " + profile.context.scope.id());
            errorHandler(error);
            return;
         }
         if (getServerBoolOption(kAuthRefreshTokens))
            profile.config.environment.push_back(std::make_pair(kRstudioRefreshTokenEnvVar, token.value().plainTextToken));

         // write the profile to a string, which will be written to the
         // launcher process via stdin
         std::string profileStr = r_util::sessionLaunchProfileToJson(profile).write();
         job.stdin = profileStr;

         // Track successful session launches, by editor
         //
         // Currently the same tag string is used to identify a job as a session and a session as using the rstudio editor
         // To work around this for now, we default to the RStudio editor and explicitly check for every other editor.
         // It would be better to default to an unknown editor and then check if we are using rstudio, but we can't.
         // See #8516
         std::string editor = metrics::kEditorRStudio;
         code_server::Product product = code_server::Product::UNKNOWN;
         if (job.hasTag(kLauncherJupyterSessionTag))
         {
            editor = metrics::kEditorJupyter;
         }
         else if (job.hasTag(kLauncherVSCodeSessionTag))
         {
            editor = metrics::kEditorVSCode;
            product = code_server::Product::VSCode;
         }
         else if (job.hasTag(kLauncherPositronSessionTag))
         {
            editor = metrics::kEditorPositron;
            product = code_server::Product::Positron;

            // Pass any enforced settings to positron via an environment variable
            user_profiles::UserProfile userProfile = user_profiles::profileForUser(profile.context.username);
            if (userProfile.positronEnforcedSettings != nullptr)
            {
               job.environment.push_back(std::make_pair(kPositronEnforcedSettingsEnvVar,
                  userProfile.positronEnforcedSettings->write()));

               ILOGF("Positron enforced settings from file: {} for user {} when launching session {}, passed to Positron.",
                     userProfile.positronEnforcedSettingPath.has_value() ?  userProfile.positronEnforcedSettingPath.value().getAbsolutePath() : std::string("unknown"),
                     profile.context.username,
                     profile.context.scope.id());
            }
         }

         // Update the active_sessions_metadata table with the launching session
         //
         // We'd like to record the session launch to DB after the response from the job launcher. Currently however, the transition to pending
         // will occur, as the job launcher does not wait for us and sends an status changes to the "global status monitor" to before the
         // response handler is called. So we record the session launch here, before submitting the job to record state changes in order.
         using namespace auth::handler;
         boost::shared_ptr<UserSession> userSession = UserSession::getOrCreateUserSession(profile.context.username);
         if (userSession)
         {
            const std::string sessionId = profile.context.scope.id(); // Don't use session id, which is the long version of concat ids

            const std::string userName = profile.context.username;
            const std::string project = profile.context.scope.project();
            const core::system::UidType userId = user.getUserId();
            const core::FilePath workingDirectory(job.workingDirectory);
            const std::string label = launchParams.name();
            const core::json::Object launchParamsJson = launchParams.toJson();
            const std::string workbench = profile.context.scope.workbench();

            size_t numAffectedRows = 0;
            Error error = storage::recordSessionLaunch(sessionId, userId, userName, workbench, project, workingDirectory, label, launchParamsJson, &numAffectedRows);
            if (error)
            {
               LOG_ERROR(error);
            }
            else if (!numAffectedRows)
            {
               // This could occur when session-use-file-storage=0 and a row already exists from rworkspaces or another node getting there first
               LOG_DEBUG_MESSAGE("No rows were inserted from rserver when recording session launch for User: " + userName + " Session: " + sessionId);
            }

            // Record session's token to database, with default expiry
            auto tokenHash = session::rpc_refresh::sessionRefreshTokenManager().recordTokenForID(token.value(), rpcCookie);
            if (!tokenHash)
            {
               error = tokenHash.error();
               error.addProperty("description", "Failed to create session token for User: " + userName + " Session: " + sessionId);
               errorHandler(error);
               return;
            }

            auto hashId = token.value().identity + "****************************";
            LOG_DEBUG_MESSAGE("Allocated " + hashId + " for User: " + userName + " Session: " + sessionId);
         }

         const http::ResponseHandler handlerWrapper = [=](const http::Response& resp)
         {
            responseHandler(resp);
            if (resp.statusCode() == 200)
            {
               if (userSession)
               {
                  std::string guid(userSession->guid());
                  metrics::sessionLaunch(editor, guid);
               }
               else
               {
                  LOG_ERROR_MESSAGE(
                     "Unable to create user session for: '" + profile.context.username +
                     "' No statistics recorded for session launch.");
               }

               if (product == code_server::Product::VSCode)
               {
                  vscode::sendHeartbeatIfEnabled(
                     profile.context.scope.sessionId(),
                     profile.context.username);
               }
               else if (product == code_server::Product::Positron)
               {
                  positron::sendHeartbeatIfEnabled(
                     profile.context.scope.sessionId(),
                     profile.context.username);
               }
            }
         };

         error = launcherClient->submitJob(
            profile.context.username, job, handlerWrapper, errorHandler);
         if (error)
         {
            errorHandler(error);
         }
      },
      errorHandler);
}

Error getLaunchParameters(const json::JsonRpcRequest& jsonRequest,
                          LaunchParameters* pLaunchParams)
{
   json::Value jsonParams;
   Error error;
   auto paramIter = jsonRequest.kwparams.find("launch_parameters");
   if (paramIter != jsonRequest.kwparams.end() &&
       (*paramIter).getValue().isObject())
   {
      error = LaunchParameters::fromJson((*paramIter).getValue().getObject(),
                                         pLaunchParams);
   }
   else
   {
      error = Error(core::json::errc::LaunchParametersMissing, ERROR_LOCATION);
   }
   return error;
}

Error launchSession(const r_util::SessionLaunchProfile& profile,
                    const std::vector<std::string>& args,
                    const json::JsonRpcRequest& jsonRequest,
                    const http::Request& request,
                    const http::ResponseHandler& responseHandler,
                    const http::ErrorHandler& errorHandler)
{
   LaunchParameters launchParams;
   std::string sessionUrl;

   // Return an error any time there are problems with the launchParams.
   // Previously, errors to invalid launch_params were ignored but now that
   // this is used by the workbench api, that causes really misleading errors
   // and behavior to just ignore launch_params when anything required is
   // missing especially with lots of required empty params.
   Error error = getLaunchParameters(jsonRequest, &launchParams);
   if (error)
   {
      error.addProperty("session", profile.context.scope.id());
      return error;
   }

   // extract session url (needed when creating Jupyter/External Workbench
   // sessions to set base url) note: session_url is not specified if implicitly
   // relaunching a session but since it is only needed for Jupyter/External
   // Workbench sessions, that's okay
   error = json::getOptionalParam(
       jsonRequest.kwparams, "session_url", std::string(), &sessionUrl);
   if (error)
      return error;

   return launchSession(profile,
                        args,
                        launchParams,
                        sessionUrl,
                        launcherClient(),
                        responseHandler,
                        errorHandler,
                        request.isSecure());
}

Error getSessionIdFromJob(const rstudio::job_launcher::impls::JobPtr& pJob,
                          std::string* pSessionId)
{
   // get the session id from the job tags
   std::vector<std::string>::const_iterator iter =
       std::find_if(pJob->tags.begin(),
                    pJob->tags.end(),
                    [=](const std::string& tag)
                    { return boost::starts_with(tag, kSessionIdTag); });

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

std::string getSessionJobStatus(const std::string& sessionId)
{
   std::string result;
   if (s_jobStatusCache.get(sessionId, &result))
      return result;
    return std::string();
}

void updateSessionJobStatus(const std::string& sessionId, const std::string& jobStatus)
{
   s_jobStatusCache.insert(sessionId, jobStatus);
}

std::string getEditorFromJob(const rstudio::job_launcher::impls::JobPtr& pJob)
{
   // Nothing in the Job that says definitively if it's a notebook or lab
   if (pJob->hasTag(kLauncherJupyterSessionTag))
      return "jupyter";
   else if (pJob->hasTag(kLauncherVSCodeSessionTag))
      return "vscode";
   else if (pJob->hasTag(kLauncherPositronSessionTag))
      return "positron";
   // should be last because all workbench jobs have this tag
   else if (pJob->hasTag(kLauncherRSessionTag))
      return "rstudio-pro";

   return "";
}

void initializeClusterCache(const std::string& username)
{
   auto onError = [](const Error& error)
   {
      LOG_DEBUG_MESSAGE("Error occurred getting cluster info: " +
                        error.asString());
   };
   auto onComplete = [=](const json::Object& info)
   {
      json::Array clusters;
      json::Object version;

      Error error =
          json::readObject(info, "clusters", clusters, "version", version);
      if (error)
      {
         onError(error);
         return;
      }

      rpc::populateClusterCache(clusters);

      if (!rpc::hasOnlyLocalClusterType() &&
          !gatekeeper::isFeatureAllowed(core::gatekeeper::OffHostExecution,
                                        &error))
      {
         // because it's not possible to validate the cluster types until after
         // the module has been initialized, we need to send a singal to kill
         // the server here rather than returning an error
         LOG_ERROR(error);
         core::system::sendSignalToSelf(core::system::SigTerm);
      }
   };

   launcherClient()->getInfo(username, onComplete, onError);
}

Error sendRpcRequestToEndpoints(const session_proxy::overlay::SessionJobInfo& jobInfo,
                                const std::string& username,
                                const std::string& sessionId,
                                const std::string& cookieHeader,
                                const std::string& csrfToken,
                                const std::string& method,
                                const json::Array& params,
                                const http::ResponseHandler& onResponse,
                                const http::ErrorHandler& onError)
{
   boost::shared_ptr<http::Request> pRequest(new http::Request());

   // build rpc call
   core::json::Object rpcJson;
   rpcJson["method"] = method;

   // deduce parameter format based on json type
   if (params.isArray())
      rpcJson["params"] = params;
   else if (params.isObject())
      rpcJson["kwparams"] = params;

   pRequest->setContentType("application/json");
   pRequest->setUri("/rpc/" + method);
   pRequest->setBody(rpcJson.write());
   pRequest->setHeader("Connection", "close");
   if (!cookieHeader.empty())
      pRequest->setHeader("Cookie", cookieHeader);
   pRequest->setHeader(kRStudioUserIdentityDisplay, username);
   if (!csrfToken.empty())
      pRequest->setHeader(kCSRFTokenHeader, csrfToken);
   pRequest->setMethod("POST");

   signRequest(*pRequest);

   LOG_DEBUG_MESSAGE("Sending rpc request to session: " + username + ":" + sessionId + " for: " + pRequest->uri());

   boost::shared_ptr<rstudio::job_launcher::client::SessionEndpoints>
       pEndpoints(new rstudio::job_launcher::client::SessionEndpoints(jobInfo.endpoints));

   launcherClient()->sendRequestToEndpoints(
       pEndpoints,
       pRequest,
       sessionId,
       jobInfo.sessionSslCert,
       getServerBoolOption(kSessionSslVerifyCerts),
       getSessionSslVerifyAddress(),
       getServerIntOption(kLauncherSessionsConnectionTimeoutSeconds, 0),
       onResponse,
       onError);

   return Success();
}

void sendRpcToSession(const std::string& username,
                      const std::string& sessionId,
                      const std::string& cookieHeader,
                      const std::string& csrfToken,
                      const std::string& method,
                      const json::Array& params,
                      const http::ResponseHandler& onResponse,
                      const http::ErrorHandler& onError)
{
   session_proxy::overlay::getLauncherSessionJobInfo(sessionId, username,
         [=](const session_proxy::overlay::SessionJobInfo& jobInfo, const bool cachedJobInfo)
         {
            sendRpcRequestToEndpoints(jobInfo, username, sessionId, cookieHeader, csrfToken, method, params, onResponse, onError);
         },
         [=](const core::Error& error)
         {
            Error lookupErr = error;
            lookupErr.addProperty("description", "Error in job lookup for uncached sessionJobInfo for session: " + sessionId);
            LOG_ERROR(lookupErr);

            onError(systemError(boost::system::errc::connection_refused, ERROR_LOCATION));
         }, "sending  " + method + " to session id: " + sessionId);
}

Error sendJobSessionRequest(const http::Request& request,
                            const rstudio::job_launcher::impls::JobPtr& pJob,
                            const http::ResponseHandler& onResponse,
                            const http::ErrorHandler& onError,
                            const StaleEndpointHandler& onStaleEndpoint)
{
   boost::shared_ptr<http::Request> pRequest(new http::Request());
   pRequest->assign(request);
   pRequest->setHeader(kRStudioUserIdentityDisplay, pJob->user);

   Error error = signRequest(*pRequest);
   if (error)
      return error;

   auto sendRequest =
       [=](const rstudio::job_launcher::client::SessionEndpoints& endpoints,
           const std::string& sessionId,
           const std::string& sessionSslCert,
           const http::ErrorHandler& errorHandler)
   {
      boost::shared_ptr<rstudio::job_launcher::client::SessionEndpoints>
          pEndpoints(
              new rstudio::job_launcher::client::SessionEndpoints(endpoints));
      launcherClient()->sendRequestToEndpoints(
          pEndpoints,
          pRequest,
          sessionId,
          sessionSslCert,
          getServerBoolOption(kSessionSslVerifyCerts),
          getSessionSslVerifyAddress(),
          getServerIntOption(kLauncherSessionsConnectionTimeoutSeconds, 0),
          onResponse,
          errorHandler);
   };

   std::string sessionId;
   std::string sessionSslCert;

   error = getSessionIdFromJob(pJob, &sessionId);
   if (error)
      return error;

   // For local launcher sessions, we proxy distributed_event requests to
   // another rserver in the cluster
   if (load_balancer::proxyJobSessionRpcRequest(
           pRequest, sessionId, pJob->user, pJob->id, onResponse, onError))
      return Success();

   // Need the sessionSslCert that should be cached in the Job's env if using
   // auto-certs because we use it for the root CA in verifying SSL connections
   if (useSessionSslAutoCert())
   {
      sessionSslCert = rstudio::job_launcher::client::getJobEnvVar(
          pJob, kSessionSslCertEnvVar);
      if (sessionSslCert.empty())
         LOG_WARNING_MESSAGE("Missing sessionSslCert from Job's environment "
                             "when using auto-certs for session: " +
                             sessionId);
   }

   rstudio::job_launcher::client::SessionEndpoint sessionEndpoint;
   // For k8s, we can get the port from the job info and don't need to scan the
   // output unless session ssl is enabled. Then we need to use the output
   // method to get the protocol. Also, to be consistent with the proxy code, if
   // session-ssl-enabled is true, we'll override the default protocol with
   // https.
   bool requirePortBound = getServerBoolOption(kSessionSslEnabled);
   bool forceSslEndpoints =
       requirePortBound &&
       isSessionSslEnabled(pJob->hasTag(kLauncherVSCodeSessionTag));
   if (getCachedSessionEndpoint(sessionId, pJob->user, &sessionEndpoint))
   {
      rstudio::job_launcher::client::SessionEndpoints cachedEndpoints;
      cachedEndpoints.push_back(sessionEndpoint);
      sendRequest(
          cachedEndpoints,
          sessionId,
          sessionSslCert,
          [=](const Error& requestError)
          {
             LOG_DEBUG_MESSAGE(
                 "Error occurred sending request: " + pRequest->uri() +
                 " error: " + requestError.asString());

             removeSessionCaches(sessionId, pJob->user);

             // cached endpoint no longer works - try to get latest endpoints
             Error error = launcherClient()->getJobEndpoints(
                 pJob->id,
                 kContainerSessionDefaultPort,
                 pJob->user,
                 boost::regex(kRSessionPortRegex),
                 [=](const rstudio::job_launcher::client::SessionEndpoints&
                         jobEndpoints,
                     const rstudio::job_launcher::impls::JobPtr& pEndpointsJob)
                 {
                    rstudio::job_launcher::client::SessionEndpoints
                        updatedEndpoints = jobEndpoints;
                    if (forceSslEndpoints)
                    {
                       for (rstudio::job_launcher::client::SessionEndpoint&
                                endpoint : updatedEndpoints)
                          endpoint.protocol = "https";
                    }

                    if (updatedEndpoints.size() > 0)
                       LOG_DEBUG_MESSAGE(
                           "Resending job session request with new endpoint: " +
                           updatedEndpoints.front().host);
                    else
                       LOG_DEBUG_MESSAGE("No endpoints in error handler for "
                                         "job session request");

                    for (rstudio::job_launcher::client::SessionEndpoint&
                             endpoint : updatedEndpoints)
                    {
                       // When launcher-local-proxy=1 if the endpoint is on
                       // another cluster node, let the caller handle this
                       // error. Either we retry by proxying it to another
                       // rserver, or for the distributed events case we just
                       // skip these requests because the distributed event goes
                       // to all rserver nodes.
                       if (load_balancer::needsServerProxy(endpoint.host))
                       {
                          LOG_DEBUG_MESSAGE(
                              "Found remote job endpoint in "
                              "sendJobSessionRequest - needs server proxy");
                          removeSessionCaches(sessionId, pJob->user);
                          onStaleEndpoint();
                          return;
                       }
                    }

                    sendRequest(
                        updatedEndpoints, sessionId, sessionSslCert, onError);
                 },
                 onError,
                 requirePortBound);
             if (error)
                LOG_ERROR(error);
          });
   }
   else
   {
      // no cached endpoint so go fetch it
      error = launcherClient()->getJobEndpoints(
          pJob->id,
          kContainerSessionDefaultPort,
          pJob->user,
          boost::regex(kRSessionPortRegex),
          [=](const rstudio::job_launcher::client::SessionEndpoints&
                  jobEndpoints,
              const rstudio::job_launcher::impls::JobPtr& pEndpointsJob)
          {
             rstudio::job_launcher::client::SessionEndpoints updatedEndpoints =
                 jobEndpoints;
             if (forceSslEndpoints)
             {
                for (rstudio::job_launcher::client::SessionEndpoint& endpoint :
                     updatedEndpoints)
                   endpoint.protocol = "https";
             }

             if (jobEndpoints.size() > 0)
                LOG_DEBUG_MESSAGE(
                    "Sending job session request with new endpoints: " +
                    pRequest->uri() + " to: " + jobEndpoints.front().host);

             for (rstudio::job_launcher::client::SessionEndpoint& endpoint :
                  updatedEndpoints)
             {
                // When launcher-local-proxy=1 if the endpoint is on another
                // cluster node, let the caller handle this error. Either we
                // retry by proxying it to another rserver, or for the
                // distributed events case we just skip these requests because
                // the distributed event goes to all rserver nodes.
                if (load_balancer::needsServerProxy(endpoint.host))
                {
                   LOG_DEBUG_MESSAGE(
                       "Found remote job endpoint in sendJobSessionRequest for "
                       "uncached endpoints");
                   removeSessionCaches(sessionId, pJob->user);
                   onStaleEndpoint();
                   return;
                }
             }
             sendRequest(updatedEndpoints, sessionId, sessionSslCert, onError);
          },
          onError,
          requirePortBound);
   }
   return error;
}

Error signRequest(http::Request& request)
{
   return server_core::sessions::signRequest(getPrivateKey(), request);
}

boost::shared_ptr<rstudio::job_launcher::client::LauncherClient>
launcherClient()
{
   return s_launcherClient;
}

bool getCachedSessionEndpoint(
    const std::string& sessionId,
    const std::string& username,
    rstudio::job_launcher::client::SessionEndpoint* pOutEndpoint)
{
   std::string key =
       session_proxy::overlay::getSessionCacheKey(sessionId, username);
   bool res = s_endpointCache.get(key, pOutEndpoint);
   if (!res)
   {
      session_proxy::overlay::SessionJobInfo jobInfo;
      if (session_proxy::overlay::getCachedSessionJobInfo(sessionId, username, &jobInfo))
      {
         // Using the first ip-address returned - should we instead choose a preferred one?  Or
         // get the job launcher to only return one. This seems like it could be a source of random
         // delays if the launcher returns an ip-address which does not respond to packets.
         *pOutEndpoint = jobInfo.endpoints.front();
         return true;
      }
   }
   return res;
}

void removeCachedSessionEndpoint(const std::string& sessionId,
                                 const std::string& username)
{
   std::string key =
       session_proxy::overlay::getSessionCacheKey(sessionId, username);
   s_endpointCache.remove(key);
}

void removeSessionCaches(const std::string& sessionId,
                         const std::string& username)
{
   removeCachedSessionEndpoint(sessionId, username);
   session_proxy::overlay::removeCachedSessionJobInfo(sessionId, username);
   session_proxy::overlay::removeCachedSessionProxyPort(sessionId, username);
}

void cacheSessionEndpoint(
    const std::string& sessionId,
    const std::string& username,
    const rstudio::job_launcher::client::SessionEndpoint& endpoint)
{
   std::string key =
       session_proxy::overlay::getSessionCacheKey(sessionId, username);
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
   bool checkCallbackSpecified =
       checkFlags & JobsEnabledCheck::CHECK_CALLBACK_SPECIFIED;

   if (checkLicense && !activation::launcherEnabled())
      return false;

   if (launcherSessionsEnabled(checkLicense))
   {
      return (checkCallbackSpecified)
                 ? !getServerStringOption(kLauncherSessionsCallbackAddress)
                        .empty()
                 : true;
   }
   else
   {
      // When using regular sessions, only need launcher to be configured
      // in order to support ad-hoc jobs.
      return !getServerStringOption(kLauncherAddress).empty();
   }
}

boost::shared_ptr<rstudio::job_launcher::client::LauncherClient>
createLauncherClient(boost::asio::io_context& ioContext)
{
   const std::string& port = getServerStringOption(kLauncherPort);
   if (port.empty())
   {
      return boost::make_shared<rstudio::job_launcher::client::LauncherClient>(
          ioContext, getServerStringOption(kLauncherAddress));
   }
   else
   {
      return boost::make_shared<rstudio::job_launcher::client::LauncherClient>(
          ioContext,
          getServerStringOption(kLauncherAddress),
          port,
          getServerBoolOption(kLauncherUseSsl),
          getServerBoolOption(kLauncherVerifySslCerts));
   }
}

std::string formatCallbackAddress(const std::string& rawAddress,
                                  bool sslEnabled,
                                  const std::string& defaultPort)
{
   std::string addr = rawAddress;
   bool hadScheme = (addr.rfind("http", 0) == 0);
   if (!hadScheme)
   {
      std::string scheme = sslEnabled ? "https://" : "http://";
      if (addr.find(':') != std::string::npos && addr[0] != '[')
         addr = scheme + "[" + addr + "]";
      else
         addr.insert(0, scheme);
   }
   const boost::regex urlRegex(R"(https?://(\[[^\]]+\]|[^/:]+)(:[0-9]+)?(/.*)?)");
   boost::smatch match;
   if (!boost::regex_match(addr, match, urlRegex) || !match[2].matched)
   {
      // Only add the default port if:
      // 1. The original address had no scheme (bare hostname/IP we constructed), OR
      // 2. The URL has no path component (just scheme + host, clearly missing port)
      //
      // If the admin provided a full URL with a path but no port
      // (e.g. https://server/rstudio), they likely have a proxy in front and
      // intentionally omitted the port. Respect that to maintain backward
      // compatibility.
      if (!hadScheme || !match[3].matched)
      {
         if (match[3].matched)
         {
            // There's a path — insert port before it
            std::string::size_type pathPos = match.position(3);
            addr.insert(pathPos, ":" + defaultPort);
         }
         else
         {
            addr.append(":" + defaultPort);
         }
      }
   }
   return addr;
}

void addRpcEnvVars(const http::Cookie& cookie,
                   system::Options& env)
{
   // We intentionally send the HTTP Header style cookie here so it
   // can be stamped into TCP requests made by the session.
   // This contrasts with the non-HTTP cookie value we store in the database
   // which works because validateSecureCookie() will de-HTTP-ize the
   // cookie header before validating it with the database value
   env.push_back({kRstudioRpcCookieEnvVar, cookie.cookieHeaderValue()});

   bool sslEnabled = getServerBoolOption(kSslEnabled);
   std::string addr = formatCallbackAddress(
      getServerStringOption(kLauncherSessionsCallbackAddress),
      sslEnabled,
      options().wwwPort(sslEnabled));
   env.push_back({kServerAddressEnvVar, addr});
}

Error initialize()
{
   using namespace core::system;

   Error error = rstudio::job_launcher::config::initialize();
   if (error)
      return error;

   // RPC used to detect if ad-hoc launcher jobs are available; this needs to be
   // available even if job-launcher and/or launcher jobs are not
   session_rpc::addHttpProxyHandler(
       "/job_launcher_rpc/jobs_feature_available",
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

      // check to make sure callback address is not empty
      // launcher sessions must have this to be able to connect back to rserver
      // for RPC calls - it is almost certainly an error to not specify this
      if (getServerStringOption(kLauncherSessionsCallbackAddress).empty())
      {
         LOG_WARNING_MESSAGE(kLauncherSessionsCallbackAddress
                             " was not specified, but Launcher sessions"
                             " are enabled. In order for Launcher sessions to "
                             "communicate back to rserver"
                             " to stream job statuses, this MUST be set. See "
                             "the documentation for more details");
      }
   }

   // container configuration files
   FilePath mountsFile = core::system::xdg::findSystemConfigFile(
       "job launcher mounts", kLauncherMountsFile);
   error = parseLauncherMountsFile(mountsFile);
   if (error)
   {
      LOG_ERROR_MESSAGE("Could not parse " + mountsFile.getAbsolutePath() +
                        " file");
      return error;
   }

   FilePath envFile = core::system::xdg::findSystemConfigFile(
       "job launcher environment", kLauncherEnvFile);
   error = parseLauncherEnvironmentFile(envFile);
   if (error)
   {
      LOG_ERROR_MESSAGE("Could not parse " + envFile.getAbsolutePath() +
                        " file");
      return error;
   }

   FilePath portsFile = core::system::xdg::findSystemConfigFile(
       "job launcher ports", kLauncherPortsFile);
   error = parseLauncherPortsFile(portsFile);
   if (error)
   {
      LOG_ERROR_MESSAGE("Could not parse " + portsFile.getAbsolutePath() +
                        " file");
      return error;
   }

   // validate that we haven't configured any settings not supported by our
   // license
   error = validateGatedFeatureConfigurations();
   if (error)
      return error;

   // parse allowed container images
   error = parseLauncherSessionsContainerImages();
   if (error)
      return error;

   error = parseAdhocJobsContainerImages();
   if (error)
      return error;

   // initialize launcher rpc
   // we always do this if the job launcher information is available,
   // regardless of whether or not launcher sessions are enabled
   // (we might want to allow access to launcher jobs without launcher sessions,
   // for example)
   error = rpc::initialize();
   if (error)
      return error;

   // initialize global client used by other server modules
   s_launcherClient = createLauncherClient(server::server()->ioContext());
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

   initializeClusterCache(options().serverUser());

   return Success();
}

bool isLocalAddress(const std::string& address)
{
   return address == "localhost" ||
          address == "127.0.0.1" ||
          address == "::1";
}

bool isLauncherLocal()
{
   return isLocalAddress(getServerStringOption(kLauncherAddress));
}

} // namespace job_launcher
} // namespace server
} // namespace rstudio
