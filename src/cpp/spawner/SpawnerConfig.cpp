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

#include <set>
#include <iostream>

#include <boost/variant.hpp>
#include <boost/regex.hpp>
#include <boost/foreach.hpp>
#include <boost/algorithm/string/predicate.hpp>
#include <boost/program_options.hpp>

#include <core/Algorithm.hpp>
#include <core/Error.hpp>
#include <core/FilePath.hpp>
#include <core/Log.hpp>
#include <core/ProgramOptions.hpp>
#include <core/FileSerializer.hpp>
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

class ConfigParam
{
public:
   ConfigParam(const std::string& key, void* storeTo, const std::type_info& type, const std::string& desc, bool required)
      : key_(key), storeTo_(storeTo), type_(type), desc_(desc), required_(required) {}

   core::Error set(const std::string& value)
   {
      try
      {
         if (strcmp(type_.name(), "int") == 0)
         {
            int val = boost::lexical_cast<int>(value);
            *(int*)(storeTo_) = val;
         }
         else if (strcmp(type_.name(), "double") == 0)
         {
            double val = boost::lexical_cast<double>(value);
            *(double*)(storeTo_) = val;
         }
         else if (strcmp(type_.name(), "bool") == 0)
         {
            bool val = boost::lexical_cast<bool>(value);
            *(bool*)(storeTo_) = val;
         }
         else
         {
            return systemError(boost::system::errc::invalid_argument,
                               std::string("Configuration value type not supported: ") + type_.name(),
                               ERROR_LOCATION);
         }
      }
      catch (const boost::bad_lexical_cast&)
      {
         return systemError(boost::system::errc::protocol_error,
                            "Value for key was not of the expected type. Value was " +
                            value + " which is not of type " + type_.name(),
                            ERROR_LOCATION);
      }

      return Success();
   }

private:
   std::string key_;
   void* storeTo_;
   const std::type_info& type_;
   std::string desc_;
   bool required_;
};


class ConfigParams
{
public:
   template <typename T>
   void addConfigParam(const std::string& key, T* outParam, const std::string& desc, const T& defaultValue)
   {
      boost::program_options::typed_value<T> typedVal(outParam);

      ConfigParam param(key, outParam, typedVal.value_type(), desc, false);
      *outParam = defaultValue;

      params_.insert(std::make_pair(key, param));
   }

   template<typename T>
   void addConfigParam(const std::string& key, T* outParam, const std::string& desc)
   {
      boost::program_options::typed_value<T> typedVal(outParam);

      ConfigParam param(key, outParam, typedVal.value_type(), desc, true);
      params_.insert(std::make_pair(key, param));
   }

   core::Error set(const std::string& key, const std::string& value)
   {
      std::map<std::string, ConfigParam>::iterator iter = params_.find(key);
      if (iter == params_.end())
      {
         return systemError(boost::system::errc::invalid_argument,
                            "Parameter not supported. Please remove it: " + key,
                            ERROR_LOCATION);
      }

      return iter->second.set(value);
   }

private:
   std::map<std::string, ConfigParam> params_;
};

class Config::impl : public Config
{
public:
   impl()
   {
      // initialize program params to specify the params we accept
      // other params are created as the subobjects (like cluster) are created
      makeServerParams();
   }

   core::Error read()
   {
      // check for spawner config file
      FilePath configFile(kSpawnerConfig);
      if (!configFile.exists())
      {
         return systemError(boost::system::errc::no_such_file_or_directory,
                            std::string("Job Spawner configuration file not found at ") + kSpawnerConfig, ERROR_LOCATION);
      }

      // read file
      std::vector<std::string> lines;
      Error error = core::readStringVectorFromFile(configFile, &lines);
      if (error)
         return error;

      // parse config settings
      std::string section;
      boost::shared_ptr<Cluster> currentClusterPtr;
      BOOST_FOREACH(const std::string& line, lines)
      {
         // skip comments
         if (boost::algorithm::starts_with(line, "#"))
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
               currentClusterPtr = clusters_.back();
            }
            else
            {
               return systemError(boost::system::errc::protocol_error,
                                  std::string("Unknown section name in ") +  kSpawnerConfig ": '" + name + "'.",
                                  ERROR_LOCATION);
            }
         }
         else
         {
            std::vector<std::string> lineParts;
            boost::algorithm::split(lineParts, line, boost::is_any_of("="));
            if (lineParts.size() != 2)
            {
               return systemError(boost::system::errc::protocol_error,
                                  std::string("Invalid line: ") + line + " . Expected key=value format.",
                                  ERROR_LOCATION);
            }

            const std::string& key = lineParts[0];
            const std::string& value = lineParts[1];

            if (section == "server")
            {

               Error err = addServerConfigValue(key, value);
               if (err) return err;
            }
            else
            {
               Error err = addClusterConfigValue(currentClusterPtr, key, value);
               if (err) return err;
            }
         }
      }

      return validateConfig();
   }

private:
   // server config params
   ConfigParams serverSettings_;

   void makeServerParams()
   {
      // server params
      serverSettings_.addConfigParam<std::string>("address", &address_,
                                                  "address that the Job Spawner server will bind to");
      serverSettings_.addConfigParam<std::string>("admin-user", &adminUser_,
                                                  "administrator account that can control all user jobs",
                                                  "rstudio-server");
      serverSettings_.addConfigParam<bool>("authorization-enabled", &authEnabled_,
                                           "whether or not authorization is enabled");
   }

   ConfigParams makeClusterParams(boost::shared_ptr<Cluster>& cluster)
   {
      // cluster params
      ConfigParams params;
      params.addConfigParam<std::string>("type", &cluster->type_, "type of the cluster");
      params.addConfigParam<std::string>("exe", &cluster->pluginFile_, "location of plugin executable");
      params.addConfigParam<std::string>("name", &cluster->name_, "friendly name of the cluster");
      params.addConfigParam<std::string>("allowed-groups", &cluster->allowedGroups_,
                                         "list of groups allowed to access the cluster", "");

      return params;
   }

   core::Error addServerConfigValue(const std::string& key, const std::string& value)
   {
      Error error = serverSettings_.set(key, value);
      if (error)
         return error;

      return Success();
   }

   core::Error addClusterConfigValue(boost::shared_ptr<Cluster>& cluster, const std::string& key, const std::string& value)
   {
      ConfigParams params = makeClusterParams(cluster);
      Error error = params.set(key, value);
      if (error)
         return error;

      return Success();
   }

   core::Error validateConfig()
   {
      // validate that there is a secure-cookie-key and that it
      // has the correct permissions
      // sudo sh -c "echo `uuid` > /etc/rstudio/secure-cookie-key"
      // sudo chmod 0600 /etc/rstudio/secure-cookie-key
      FilePath cookieKey("/etc/rstudio/secure-cookie-key");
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
               std::string("The config file ") + cookieKey.absolutePath() + " must have "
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
            std::string("The config file ") + cookieKey.absolutePath() + " must be "
            "provided in order for the Job Spawner to run. "
            "Create this file, write a unique key (e.g. a uuid) into it "
            "and change its file permissions to user read/write "
            "as follows: sudo chmod 0600 " + cookieKey.absolutePath(),
            ERROR_LOCATION);
      }

      return Success();
   }
};

Config::Config() : pImpl_(new Config::impl()),
                   authEnabled_(true)
{
}

Error Config::read()
{
   return pImpl_->read();
}

Config& config()
{
   static Config instance;
   return instance;
}

} // namespace spawner
} // namespace rstudio
