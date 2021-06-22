/*
 * LauncherConfig.cpp
 *
 * Copyright (C) 2021 by RStudio, PBC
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

#include <launcher/LauncherConfig.hpp>

#include <iostream>
#include <set>

#include <boost/algorithm/string/predicate.hpp>
#include <boost/program_options.hpp>
#include <boost/regex.hpp>
#include <boost/thread.hpp>

#include <core/Algorithm.hpp>
#include <shared_core/Error.hpp>
#include <shared_core/FilePath.hpp>
#include <core/FileSerializer.hpp>
#include <core/http/Util.hpp>
#include <core/Log.hpp>
#include <core/ProgramOptions.hpp>
#include <core/system/PosixSystem.hpp>
#include <core/system/PosixUser.hpp>
#include <core/system/Xdg.hpp>

#include <launcher/ConfigConstants.hpp>
#include <launcher/ConfigParams.hpp>
#include <launcher/plugins/Plugin.hpp>
#include <launcher/plugins/PluginMessageHandler.hpp>
#include <launcher/Util.hpp>

#define kLocalPluginDefaultPath       "/usr/lib/rstudio-server/bin/rstudio-local-launcher"
#define kKubernetesPluginDefaultPath  "/usr/lib/rstudio-server/bin/rstudio-kubernetes-launcher"
#define kSlurmPluginDefaultPath       "/usr/lib/rstudio-server/bin/rstudio-slurm-launcher"


using namespace rstudio::core;

namespace rstudio {
namespace job_launcher {

namespace {

Error invalidLineError(const std::string& line, const ErrorLocation& location)
{
   std::string configFile = core::system::xdg::systemConfigFile(kConfigFile).getAbsolutePath();
   return systemError(boost::system::errc::protocol_error,
                      "Invalid line in " + configFile + " config file: " + line +
                         "; Lines must either be section headers or a value within a section.",
                      location);
}

// static shared pointer to hold singleton config instance
boost::shared_ptr<Config> s_config;

} // anonymous namespace

// Config impl's definition
class Config::impl
{
private:
   friend class Config;
   std::string file_;

   // config settings
   ConfigParams serverSettings_;
   std::vector<ConfigParams> clusterSettings_;

   // config members
   std::string address_;
   std::string port_;
   bool enableSsl_;
   std::string certFile_;
   std::string certKeyFile_;
   std::string serverUser_;
   std::string adminGroup_;
   bool authEnabled_;
   int threadPoolSize_;
   unsigned int requestTimeoutSeconds_;
   unsigned int bootstrapTimeoutSeconds_;
   unsigned int heartbeatIntervalSeconds_;
   unsigned int jobExpiryHours_;
   uint32_t maxMessageSize_;
   bool enableDebugLogging_;
   bool unprivilegedMode_;
   std::string scratchPath_;
   std::string loggingDir_;
   std::string secureCookieKeyFile_;
   std::vector<boost::shared_ptr<Cluster> > clusters_;

   // initialize server top-level params
   void makeServerParams()
   {
      // server params
      serverSettings_.addConfigParam<std::string>(kConfigAddress, &address_,
                                                  "ip/domain socket to bind to");
      serverSettings_.addConfigParam<std::string>(kConfigPort, &port_,
                                                  "port to listen on", "");
      serverSettings_.addConfigParam<bool>(kEnableSsl, &enableSsl_,
                                           "enable/disable SSL", false);
      serverSettings_.addConfigParam<std::string>(kCertFile, &certFile_,
                                                  "certificate store file", std::string());
      serverSettings_.addConfigParam<std::string>(kCertKeyFile, &certKeyFile_,
                                                  "certificate key file", std::string());
      serverSettings_.addConfigParam<std::string>(
               kConfigServerUser, &serverUser_,
               "user that the Job Launcher server will run as (unprivileged)", "rstudio-server");
      serverSettings_.addConfigParam<std::string>(kConfigAdminGroup, &adminGroup_,
                                                  "administrator group that can control all user jobs",
                                                  std::string());
      serverSettings_.addConfigParam<bool>(kConfigAuthEnabled, &authEnabled_,
                                           "whether or not authorization is enabled",
                                           true);
      serverSettings_.addConfigParam<int>(kConfigThreadPoolSize, &threadPoolSize_,
                                          "size of the server's thread pool",
                                          std::max(4, (int)boost::thread::hardware_concurrency()));
      serverSettings_.addConfigParam<unsigned int>(
               kConfigRequestTimeoutSeconds, &requestTimeoutSeconds_,
               "how many seconds to wait before a request automatically times out", 120);
      serverSettings_.addConfigParam<unsigned int>(
               kConfigBootstrapTimeoutSeconds, &bootstrapTimeoutSeconds_,
               "maximum amount of seconds to allow a plugin to boostrap before considered a failure", 120);
      serverSettings_.addConfigParam<unsigned int>(
               kConfigHeartbeatIntervalSeconds, &heartbeatIntervalSeconds_,
               "how many seconds to wait before a heartbeat is sent", DEFAULT_HEARTBEAT_INTERVAL_SECONDS);
      serverSettings_.addConfigParam<unsigned int>(
               kConfigJobExpiryHours, &jobExpiryHours_,
               "amount of hours before completed jobs are removed from the system", DEFAULT_JOB_EXPIRY_HOURS);
      serverSettings_.addConfigParam<uint32_t>(
               kConfigMaxMessageSize, &maxMessageSize_,
               "maximum message size of plugin messages", DEFAULT_MAX_MESSAGE_SIZE);
      serverSettings_.addConfigParam<bool>(kConfigEnableDebugLogging, &enableDebugLogging_,
                                           "enable debug (verbose) logging", false);
      serverSettings_.addConfigParam<bool>(kConfigUnprivilegedMode, &unprivilegedMode_,
                                           "unprivileged mode (run as single user, no root)", false);
      serverSettings_.addConfigParam<std::string>(kConfigScratchPath, &scratchPath_,
                                                  "scratch path for storing files used by the Launcher",
                                                  "/var/lib/rstudio-launcher");
      serverSettings_.addConfigParam<std::string>(kConfigLoggingDir, &loggingDir_,
                                                  "directory where debug logs should be written to",
                                                  "/var/log/rstudio/launcher");
      serverSettings_.addConfigParam<std::string>(kConfigSecureCookieKeyFile, &secureCookieKeyFile_,
                                                  "secure cookie key file path override", "");
   }

   // initialize cluster params (one per cluster object)
   ConfigParams makeClusterParams(boost::shared_ptr<Cluster>& cluster)
   {
      // cluster params
      ConfigParams params;
      params.addConfigParam<std::string>(kConfigClusterType,
                                         &cluster->type_,
                                         "type of the cluster");
      params.addConfigParam<std::string>(kConfigClusterExe,
                                         &cluster->pluginFile_,
                                         "location of plugin executable",
                                         std::string());
      params.addConfigParam<std::string>(kConfigClusterConfigFile,
                                         &cluster->configFile_,
                                         "location of plugin config file",
                                         std::string());
      params.addConfigParam<std::string>(kConfigClusterName,
                                         &cluster->name_,
                                         "friendly name of the cluster");
      params.addConfigParam<std::set<std::string > >(kConfigClusterAllowedGroups,
                                                     &cluster->allowedGroups_,
                                                     "list of groups allowed to access the cluster",
                                                     std::set<std::string>());

      return params;
   }

   core::Error addServerConfigValue(const std::string& key, const std::string& value)
   {
      Error error = serverSettings_.set(key, value);
      if (error)
         return error;

      return Success();
   }

   core::Error addClusterConfigValue(ConfigParams& params, const std::string& key, const std::string& value)
   {
      Error error = params.set(key, value);
      if (error)
         return error;

      return Success();
   }

   core::Error missingRequiredFieldsError(const std::string& sectionName,
                                          const std::set<std::string>& missingFields)
   {
      std::string missingRequiredFields = boost::algorithm::join(missingFields, ", ");
      boost::algorithm::trim_if(missingRequiredFields, boost::is_any_of(", "));

      return systemError(boost::system::errc::protocol_error,
                         "Configuration section " + sectionName + " missing required fields: " +
                         missingRequiredFields + ".",
                         ERROR_LOCATION);
   }

   // do validation on the config to ensure that it is well-formed
   // meaning, no required parameters are missing
   core::Error validateConfigSections()
   {
      // ensure all required config params are set
      std::set<std::string> missingParams = serverSettings_.unsetRequiredParams();
      if (missingParams.size() > 0)
         return missingRequiredFieldsError("Server", missingParams);

      for (const ConfigParams& params : clusterSettings_)
      {
         missingParams = params.unsetRequiredParams();
         if (missingParams.size() > 0)
            return missingRequiredFieldsError("Cluster", missingParams);
      }

      // ensure that we have at least one cluster defined
      if (clusters_.size() == 0)
      {
         return systemError(boost::system::errc::protocol_error,
                            std::string() + "Configuration file " + kConfigFile +
                            " is invalid. You must specify at least one Cluster to run the Job Launcher.",
                            ERROR_LOCATION);
      }

      return Success();
   }

   void setDefaultPluginFilePath(const boost::shared_ptr<Cluster>& cluster)
   {
      std::string lowerType = boost::to_lower_copy(cluster->type());

      if (lowerType == "local")
         cluster->pluginFile_ = kLocalPluginDefaultPath;

      else if (lowerType == "kubernetes")
         cluster->pluginFile_ = kKubernetesPluginDefaultPath;

      else if (lowerType == "slurm")
         cluster->pluginFile_ = kSlurmPluginDefaultPath;
   }

   // perform additional hard-validation
   // validateConfigSections() performs initial validation that ensures the config is well-formed
   // this method checks what was actually passed in to ensure that our system
   // can handle using the specified configuration
   core::Error validate()
   {
      // ensure that we have at least two threads to work with - many processes
      // in the Launcher will not work without at least two threads!
      if (threadPoolSize_ < 2)
      {
         return systemError(boost::system::errc::invalid_argument,
                            kConfigThreadPoolSize " must be set to at least 2. "
                               "It is recommended to use the default setting.",
                            ERROR_LOCATION);
      }

      // ensure that if the specified address is an IP/host and not a socket path
      // that the port was also specified
      if (http::util::isNetworkAddress(address_) && port_.empty())
      {
         std::set<std::string> missingFields;
         missingFields.insert("port");

         return missingRequiredFieldsError("Server", missingFields);
      }

      if (enableSsl_)
      {
         // cert file must be specified
         if (certFile_.empty())
            return missingRequiredFieldsError("Server", {kCertFile});

         // set key file to cert file if not provided
         if (certKeyFile_.empty())
            certKeyFile_ = certFile_;
      }

      // validate each of the plugin paths
      for (const boost::shared_ptr<Cluster>& cluster : clusters_)
      {
         if (cluster->pluginFile().isEmpty())
            setDefaultPluginFilePath(cluster);

         if (cluster->pluginFile().isEmpty())
         {
            // could not be inferred - non-standard plugin is being used
            return missingRequiredFieldsError("Cluster", {"exe"});
         }

         if (!cluster->pluginFile().exists())
         {
            return systemError(boost::system::errc::no_such_file_or_directory,
                               "Plugin file " + cluster->pluginFile().getAbsolutePath() + " for cluster "
                               + cluster->name() +
                               " does not exist. Please ensure the cluster has a valid plugin file.",
                               ERROR_LOCATION);
         }
      }

      // check to see if multiple of the same plugin is specified and pointing to the same config path
      // if that is the case, then we need to spit out a warning as it is likely not intended
      // also prevent two of the same exact plugin from being specified
      std::set<int> duplicateClusters;
      for (size_t i = 0; i < clusters_.size(); ++i)
      {
         for (size_t j = 0; j < clusters_.size(); ++j)
         {
            if (j == i)
               continue;

            if (duplicateClusters.count(i) > 0 ||
                duplicateClusters.count(j) > 0)
               continue;

            const boost::shared_ptr<Cluster>& cluster1 = clusters_.at(i);
            const boost::shared_ptr<Cluster>& cluster2 = clusters_.at(j);

            if (cluster1->name() == cluster2->name())
            {
               return systemError(boost::system::errc::protocol_error,
                                  "Plugin " + cluster1->name() + " defined multiple times",
                                  ERROR_LOCATION);
            }

            if (cluster1->pluginFile() == cluster2->pluginFile() &&
                cluster1->configFile() == cluster2->configFile())
            {
               LOG_WARNING_MESSAGE("Plugins " + cluster1->name() + " and " +
                                   cluster2->name() + " are of the same type and "
                                   "are pointing to the same configuration file. This may cause "
                                   "unintended results. Consider changing the " kConfigClusterConfigFile " setting "
                                   "for at least one of them");

               duplicateClusters.insert(i);
               duplicateClusters.insert(j);
            }
         }
      }

      // ensure that the server user exists
      core::system::User serverUser;
      Error error = core::system::User::getUserFromIdentifier(serverUser_, serverUser);
      if (error)
         return error;

      // ensure that our scratch path exists
      FilePath scratchPath(scratchPath_);
      error = scratchPath.ensureDirectory();
      if (error)
      {
         LOG_ERROR_MESSAGE("Could not create scratch path: " + scratchPath.getAbsolutePath() + ". "
                           "Please create it and ensure the server user has full (rwx) access.");
         return error;
      }

      // change the owner of the directory to the server user
      // we only attempt to do this if we are root, otherwise the command would fail
      if (core::system::effectiveUserIsRoot())
      {
         error = scratchPath.changeOwnership(serverUser);
         if (error)
         {
            error.addProperty("description",
                              "Could not change owner for path " + scratchPath.getAbsolutePath() +
                                 ". Is root squash enabled?");
            LOG_ERROR(error);
         }
      }

      // set default permissions to rwxr-xr-x to allow everyone to read/traverse
      // but give full access to the server user
      error = scratchPath.changeFileMode(core::FileMode::USER_READ_WRITE_EXECUTE_ALL_READ_EXECUTE);
      if (error)
      {
         error.addProperty("description",
                           "Could not change permissions on path " + scratchPath.getAbsolutePath() +
                              ". Is root squash enabled?");
         LOG_ERROR(error);
      }

      return Success();
   }

public:
   core::Error read(const std::vector<std::string> & lines)
   {
      // parse config settings
      std::string section;
      bool inSection = false;
      for (const std::string& line : lines)
      {
         // skip comments and whitespace
         std::string trimmedLine = string_utils::trimWhitespace(line);
         if (boost::algorithm::starts_with(line, "#") || trimmedLine.empty())
            continue;

         // check for a section
         boost::regex re("\\[\\s*([\\d\\w\\-]+)\\s*\\]");
         boost::smatch matches;
         if (boost::regex_match(line, matches, re))
         {
            std::string name = string_utils::toLower(matches[1]);
            if (name == "server")
            {
               section = name;
            }
            else if (name == "cluster")
            {
               section = name;

               // create a new cluster object for this cluster section
               clusters_.push_back(boost::shared_ptr<Cluster>(new Cluster));

               // create ConfigParams to store cluster settings
               ConfigParams params = makeClusterParams(clusters_.back());
               clusterSettings_.push_back(params);
            }
            else
            {
               return systemError(boost::system::errc::protocol_error,
                                  "Unknown section name in " kConfigFile ": '" + matches[1] + "'.",
                                  ERROR_LOCATION);
            }

            inSection = true;
         }
         else if (inSection)
         {
            std::vector<std::string> lineParts;
            boost::algorithm::split(lineParts, line, boost::is_any_of("="));
            if (lineParts.size() != 2)
            {
               return systemError(boost::system::errc::protocol_error,
                                  "Invalid line: " + line + " . Expected key=value format.",
                                  ERROR_LOCATION);
            }

            std::string key = boost::algorithm::to_lower_copy(lineParts[0]);
            const std::string& value = lineParts[1];

            if (section == "server")
            {
               Error err = addServerConfigValue(key, value);
               if (err) return err;
            }
            else
            {
               Error err = addClusterConfigValue(clusterSettings_.back(), key, value);
               if (err) return err;
            }
         }
         else
         {
            return invalidLineError(line, ERROR_LOCATION);
         }
      }

      return validateConfigSections();
   }

   impl(): authEnabled_(true)
   {
      // initialize program params to specify the params we accept
      // other params are created as the subobjects (like cluster) are created
      makeServerParams();
   }
};

Config::Config() : pImpl_(new Config::impl) {}

// public Config members

Error Config::read()
{
   std::vector<std::string> lines;
   Error error = load(&lines);
   if (error)
      return error;

   error = pImpl_->read(lines);
   if (error)
      return error;

   return Success();
}

Error Config::validate()
{
   return pImpl_->validate();
}

Error useFileConfig(const std::string& file)
{
   if (s_config)
   {
      return systemError(boost::system::errc::operation_not_permitted,
                         "Configuration type already set",
                         ERROR_LOCATION);
   }

   s_config.reset(new FileConfig(file));
   return Success();
}

Error useMemoryConfig(const std::string& configStr)
{
   if (s_config)
   {
      return systemError(boost::system::errc::operation_not_permitted,
                         "Configuration type already set",
                         ERROR_LOCATION);
   }

   s_config.reset(new MemoryConfig(configStr));
   return Success();
}

Config& config()
{
   if (!s_config)
   {
      // no configuration type explicitly set
      // return default file config
      Error error = useFileConfig(
                  core::system::xdg::systemConfigFile(kConfigFile).getAbsolutePath());
      if (error)
         LOG_ERROR(error);
   }

   return *s_config;
}

core::Error FileConfig::load(std::vector<std::string>* pLines)
{
   // check for existence config file
   FilePath configFile(file_);
   if (!configFile.exists())
   {
      return systemError(boost::system::errc::no_such_file_or_directory,
                         "Job Launcher configuration file not found at " + file_, ERROR_LOCATION);
   }

   // read file
   Error error = core::readStringVectorFromFile(configFile, pLines);
   return error;
}

core::Error MemoryConfig::load(std::vector<std::string>* pLines)
{
   boost::algorithm::split(*pLines, config_, boost::is_any_of("\n"));
   return Success();
}

const std::string& Config::address() const
{
   return pImpl_->address_;
}

const std::string& Config::port() const
{
   return pImpl_->port_;
}

bool Config::enableSsl() const
{
   return pImpl_->enableSsl_;
}

const std::string& Config::certFile() const
{
   return pImpl_->certFile_;
}

const std::string& Config::certKeyFile() const
{
   return pImpl_->certKeyFile_;
}

const std::string& Config::serverUser() const
{
   return pImpl_->serverUser_;
}

const std::string& Config::adminGroup() const
{
   return pImpl_->adminGroup_;
}

bool Config::authEnabled() const
{
   return pImpl_->authEnabled_;
}

int Config::threadPoolSize() const
{
   return pImpl_->threadPoolSize_;
}

unsigned int Config::requestTimeoutSeconds() const
{
   return pImpl_->requestTimeoutSeconds_;
}

unsigned int Config::bootstrapTimeoutSeconds() const
{
   return pImpl_->bootstrapTimeoutSeconds_;
}

unsigned int Config::heartbeatIntervalSeconds() const
{
   return pImpl_->heartbeatIntervalSeconds_;
}

unsigned int Config::jobExpiryHours() const
{
   return pImpl_->jobExpiryHours_;
}

uint32_t Config::maxMessageSize() const
{
   return pImpl_->maxMessageSize_;
}

bool Config::enableDebugLogging() const
{
   return pImpl_->enableDebugLogging_;
}

bool Config::unprivilegedMode() const
{
   return pImpl_->unprivilegedMode_;
}

core::FilePath Config::scratchPath() const
{
   return FilePath(pImpl_->scratchPath_);
}

core::FilePath Config::loggingDir() const
{
   return FilePath(pImpl_->loggingDir_);
}

core::FilePath Config::secureCookieKeyFile() const
{
   return FilePath(pImpl_->secureCookieKeyFile_);
}

const std::vector<boost::shared_ptr<Cluster> >& Config::clusters() const
{
   return pImpl_->clusters_;
}

} // namespace job_launcher
} // namespace rstudio
