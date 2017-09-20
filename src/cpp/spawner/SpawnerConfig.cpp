/*
 * SpawnerConfig.cpp
 *
 * Copyright (C) 2017 by RStudio, Inc.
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

#include <iostream>
#include <set>

#include <boost/algorithm/string/predicate.hpp>
#include <boost/foreach.hpp>
#include <boost/program_options.hpp>
#include <boost/regex.hpp>
#include <boost/thread.hpp>

#include <core/Algorithm.hpp>
#include <core/Error.hpp>
#include <core/FilePath.hpp>
#include <core/FileSerializer.hpp>
#include <core/Log.hpp>
#include <core/ProgramOptions.hpp>
#include <core/system/FileMode.hpp>
#include <core/system/PosixSystem.hpp>

#include <spawner/SpawnerConfig.hpp>

using namespace rstudio::core;
using namespace boost::program_options;

namespace rstudio {
namespace spawner {

namespace {

Error invalidLineError(const std::string& line, const ErrorLocation& location)
{
   return systemError(boost::system::errc::protocol_error,
                      "Invalid line in " kSpawnerConfig " config file: " + line +
                      "; Lines must either be section headers or a value within a section.",
                      location);
}

} // anonymous namespace

// config store and convert function definition
// these parse the incoming string value from the config and store
// and convert and store the result at the specified destination
typedef boost::function<bool (const std::string& value, void* destination)> ConfigStoreFunc;

// stores data about a single config param/field within a section
class ConfigParam
{
public:
   ConfigParam(const std::string& key, const std::string& desc, bool required,
               void* storeTo, ConfigStoreFunc storeFunc)
      : key_(key), desc_(desc), required_(required), storeTo_(storeTo),
        storeFunc_(storeFunc), set_(false)
   {
   }

   core::Error set(const std::string& value)
   {
      if (!storeFunc_(value, storeTo_))
      {
         return systemError(boost::system::errc::invalid_argument,
                            "Configuration value for key " + key_ +
                            " is invalid. Value: " + value,
                            ERROR_LOCATION);
      }

      set_ = true;
      return Success();
   }

private:
   friend class ConfigParams;
   std::string key_;
   std::string desc_;
   bool required_;
   void* storeTo_;
   ConfigStoreFunc storeFunc_;
   bool set_;
};

// stores a grouping of ConfigParam objects, such as by use of a configuration section
class ConfigParams
{
private:
   typedef std::map<std::string, ConfigParam> ParamMap;
   typedef ParamMap::value_type ParamMapValue;
   ParamMap params_;

public:
   template <typename T>
   core::Error addConfigParam(const std::string& key, T* outParam, const std::string& desc, const T& defaultValue)
   {
      return unsupportedTypeError(typeid(T).name());
   }

   template<typename T>
   core::Error addConfigParam(const std::string& key, T* outParam, const std::string& desc)
   {
      return unsupportedTypeError(typeid(T).name());
   }

   core::Error unsupportedTypeError(const std::string& name)
   {
      return systemError(boost::system::errc::protocol_error,
                         "Unsupported configuration type can not be set. Type: " + name,
                         ERROR_LOCATION);
   }

   core::Error set(const std::string& key, const std::string& value)
   {
      std::map<std::string, ConfigParam>::iterator iter = params_.find(key);
      if (iter == params_.end())
      {
         return systemError(boost::system::errc::invalid_argument,
                            "Parameter " + key + " not supported. Please remove it.",
                            ERROR_LOCATION);
      }

      return iter->second.set(value);
   }

   std::vector<std::string> unsetRequiredParams() const
   {
      std::vector<std::string> unsetParams;
      BOOST_FOREACH(const ParamMapValue& pair, params_)
      {
         if (pair.second.required_ && !pair.second.set_)
         {
            unsetParams.push_back(pair.second.key_);
         }
      }

      return unsetParams;
   }
};

#define ADD_CONFIG_CONVERTER(TYPE, FUNC)                                                    \
   template <>                                                                              \
   core::Error ConfigParams::addConfigParam <TYPE> (const std::string& key, TYPE* outParam, \
                                                    const std::string& desc,                \
                                                    const TYPE& defaultValue)               \
   {                                                                                        \
      ConfigParam param(key, desc, false, outParam, FUNC);                                  \
      *outParam = defaultValue;                                                             \
      params_.insert(std::make_pair(key, param));                                           \
      return Success();                                                                     \
   }                                                                                        \
                                                                                            \
   template<>                                                                               \
   core::Error ConfigParams::addConfigParam <TYPE> (const std::string& key,                 \
                                                    TYPE* outParam,                         \
                                                    const std::string& desc)                \
   {                                                                                        \
      ConfigParam param(key, desc, true, outParam, FUNC);                                   \
      params_.insert(std::make_pair(key, param));                                           \
      return Success();                                                                     \
   }

// config store and convert impls
bool configStoreInteger(const std::string& value, void* destination)
{
   try
   {
      int val = boost::lexical_cast<int>(value);
      *(int*)(destination) = val;
      return true;
   }
   catch (boost::bad_lexical_cast&)
   {
      return false;
   }
}

bool configStoreDouble(const std::string& value, void* destination)
{
   try
   {
      double val = boost::lexical_cast<double>(value);
      *(double*)(destination) = val;
      return true;
   }
   catch (boost::bad_lexical_cast&)
   {
      return false;
   }
}

bool configStoreBool(const std::string& value, void* destination)
{
   try
   {
      bool val = boost::lexical_cast<bool>(value);
      *(bool*)(destination) = val;
      return true;
   }
   catch (boost::bad_lexical_cast&)
   {
      return false;
   }
}

bool configStoreString(const std::string& value, void* destination)
{
   *(std::string*)(destination) = value;
   return true;
}

bool configStoreStringSet(const std::string& value, void* destination)
{
   std::vector<std::string> values;
   boost::algorithm::split(values, value, boost::is_any_of(","));
   BOOST_FOREACH(const std::string& val, values)
   {
      std::string group = string_utils::trimWhitespace(val);
      ((std::set<std::string>*)destination)->insert(group);
   }

   return true;
}

// register config conversion functions to their type
ADD_CONFIG_CONVERTER(int, configStoreInteger)
ADD_CONFIG_CONVERTER(double, configStoreDouble)
ADD_CONFIG_CONVERTER(bool, configStoreBool)
ADD_CONFIG_CONVERTER(std::string, configStoreString)
ADD_CONFIG_CONVERTER(std::set<std::string>, configStoreStringSet)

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
   std::string adminUser_;
   bool authEnabled_;
   int wwwThreadPoolSize_;
   bool enableDebugLogging_;
   std::string scratchPath_;
   std::vector<boost::shared_ptr<Cluster> > clusters_;

   // initialize server top-level params
   void makeServerParams()
   {
      // server params
      serverSettings_.addConfigParam<std::string>("address", &address_,
                                                  "address that the Job Spawner server will bind to");
      serverSettings_.addConfigParam<std::string>("admin-user", &adminUser_,
                                                  "administrator account that can control all user jobs",
                                                  "rstudio-server");
      serverSettings_.addConfigParam<bool>("authorization-enabled", &authEnabled_,
                                           "whether or not authorization is enabled",
                                           true);
      serverSettings_.addConfigParam<int>("www-thread-pool-size", &wwwThreadPoolSize_,
                                          "size of the HTTP server thread pool",
                                          (int)boost::thread::hardware_concurrency());
      serverSettings_.addConfigParam<bool>("enable-debug-logging", &enableDebugLogging_,
                                           "enable debug (verbose) logging", false);
      serverSettings_.addConfigParam<std::string>("scratch-path", &scratchPath_,
                                                  "scratch path for storing files used by the Spawner",
                                                  "/var/lib/rstudio-spawner");
   }

   // initialize cluster params (one per cluster object)
   ConfigParams makeClusterParams(boost::shared_ptr<Cluster>& cluster)
   {
      // cluster params
      ConfigParams params;
      params.addConfigParam<std::string>("type", &cluster->type_, "type of the cluster");
      params.addConfigParam<std::string>("exe", &cluster->pluginFile_, "location of plugin executable");
      params.addConfigParam<std::string>("name", &cluster->name_, "friendly name of the cluster");
      params.addConfigParam<std::set<std::string > >("allowed-groups", &cluster->allowedGroups_,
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
                                          const std::vector<std::string>& missingFields)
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
      std::vector<std::string> missingParams = serverSettings_.unsetRequiredParams();
      if (missingParams.size() > 0)
         return missingRequiredFieldsError("Server", missingParams);

      BOOST_FOREACH(const ConfigParams& params, clusterSettings_)
      {
         missingParams = params.unsetRequiredParams();
         if (missingParams.size() > 0)
            return missingRequiredFieldsError("Cluster", missingParams);
      }

      // ensure that we have at least one cluster defined
      if (clusters_.size() == 0)
      {
         return systemError(boost::system::errc::protocol_error,
                            std::string() + "Configuration file " + kSpawnerConfig +
                            " is invalid. You must specify at least one Cluster to run the Job Spawner.",
                            ERROR_LOCATION);
      }

      return Success();
   }

   // perform additional hard-validation
   // validateConfigSections() performs initial validation that ensures the config is well-formed
   // this method checks what was actually passed in to ensure that our system
   // can handle using the specified configuration
   core::Error validateConfig()
   {
      // validate each of the plugin paths
      BOOST_FOREACH(const boost::shared_ptr<Cluster>& cluster, clusters_)
      {
         if (!cluster->pluginFile().exists())
         {
            return systemError(boost::system::errc::no_such_file_or_directory,
                               "Plugin file for cluster " + cluster->name() +
                               " does not exist. Please ensure the cluster has a valid plugin file.",
                               ERROR_LOCATION);
         }
      }

      // ensure that our scratch path exists
      FilePath scratchPath(scratchPath_);
      Error error = scratchPath.ensureDirectory();
      if (error)
         return error;

      // ensure correct permissions
      error = core::system::changeFileMode(scratchPath, core::system::UserReadWriteMode);
      if (error)
         return error;

      // validate that there is a secure-cookie-key and that it
      // has the correct permissions. it is possible for this to be
      // defined in /var/lib in addition to /etc/rstudio in the single
      // node case
      FilePath cookieKey("/etc/rstudio/secure-cookie-key");
      FilePath cookieKeyBackup("/var/lib/rstudio-server/secure-cookie-key");
      if (!cookieKey.exists())
         cookieKey = cookieKeyBackup;

      if (cookieKey.exists())
      {
         using namespace core::system;
         FileMode fileMode = UserReadWriteGroupEveryoneReadMode;
         Error error = getFileMode(cookieKey, &fileMode);
         if (error && (error.code() != boost::system::errc::not_supported))
            return error;

         if (fileMode != UserReadWriteMode)
         {
            return systemError(
               boost::system::errc::permission_denied,
               "The config file " + cookieKey.absolutePath() + " must have "
               "user read/write permissions (to protect its contents). "
               "Please change its permissions to user read/write as "
               "follows: sudo chmod 0600 " + cookieKey.absolutePath(),
               ERROR_LOCATION);
         }
      }
      else
      {
         return systemError(
            boost::system::errc::no_such_file_or_directory,
            "The config file /etc/rstudio/secure-cookie-key must be "
            "provided in order for the Job Spawner to run. "
            "Create this file, write a unique key (e.g. a uuid) into it "
            "and change its file permissions to user read/write "
            "as follows: sudo chmod 0600 " + cookieKey.absolutePath(),
            ERROR_LOCATION);
      }

      return Success();
   }

public:
   core::Error read(const std::vector<std::string> & lines)
   {
      // parse config settings
      std::string section;
      bool inSection = false;
      BOOST_FOREACH(const std::string& line, lines)
      {
         // skip comments and whitespace
         std::string trimmedLine = string_utils::trimWhitespace(line);
         if (boost::algorithm::starts_with(line, "#") || trimmedLine.empty())
            continue;

         // check for a section
         boost::regex re("\\[\\s*([\\d\\w\\-]+)\\s*\\]");
         boost::smatch matches ;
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
                                  "Unknown section name in " kSpawnerConfig ": '" + matches[1] + "'.",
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

Error Config::read(bool validate)
{
   std::vector<std::string> lines;
   Error error = load(&lines);
   if (error)
      return error;

   error = pImpl_->read(lines);
   if (error)
      return error;

   if (validate)
      return pImpl_->validateConfig();

   return Success();
}

Config& config()
{
   static FileConfig instance(kSpawnerConfig);
   return instance;
}

core::Error FileConfig::load(std::vector<std::string>* pLines)
{
   // check for existence config file
   FilePath configFile(file_);
   if (!configFile.exists())
   {
      return systemError(boost::system::errc::no_such_file_or_directory,
                         "Job Spawner configuration file not found at " + file_, ERROR_LOCATION);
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

std::string Config::address() const
{
   return pImpl_->address_;
}

std::string Config::adminUser() const
{
   return pImpl_->adminUser_;
}

bool Config::authEnabled() const
{
   return pImpl_->authEnabled_;
}

int Config::wwwThreadPoolSize() const
{
   return pImpl_->wwwThreadPoolSize_;
}

bool Config::enableDebugLogging() const
{
   return pImpl_->enableDebugLogging_;
}

core::FilePath Config::scratchPath() const
{
   return FilePath(pImpl_->scratchPath_);
}

std::vector<boost::shared_ptr<Cluster> > Config::clusters() const
{
   return pImpl_->clusters_;
}

} // namespace spawner
} // namespace rstudio
