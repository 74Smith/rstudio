#include "DatabricksConfig.hpp"

#include <core/http/URL.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace databricks {

static constexpr const char* kNameParam = "name";
static constexpr const char* kUrlParam = "url";
static constexpr const char* kClientIdParam = "client-id";
static constexpr const char* kClientSecretParam = "client-secret";

DatabricksConfig::DatabricksConfig()
{
   config_.addSections({{0, std::string()}}); // i.e. no hierarchy.
   config_.addParams(kNameParam,
                     std::string(),
                     kUrlParam,
                     std::string(),
                     kClientIdParam,
                     std::string(),
                     kClientSecretParam,
                     std::string());
   config_.addValidators(
       kUrlParam,
       [this](const std::string& value, std::string* errorMessage)
       { return validateUrlParam(value, errorMessage); });
   config_.addValidators(
       kClientIdParam,
       [this](const std::string& value, std::string* errorMessage)
       { return validateClientIdParam(value, errorMessage); });
}

Error DatabricksConfig::load(const FilePath& filePath)
{
   Error error = config_.load(filePath);
   if (error)
      return error;
   return parseConfig();
}

Error DatabricksConfig::load(const std::string& configString)
{
   Error error = config_.parseString(configString);
   if (error)
      return error;
   return parseConfig();
}

Error DatabricksConfig::addInstance(const DatabricksInstance& instance)
{
   if (exists(instance))
      return systemError(
          boost::system::errc::protocol_error,
          "Duplicate Databricks instance found in config for instance url: " +
              instance.url,
          ERROR_LOCATION);
   instances_.push_back(instance);
   return Success();
}

const DatabricksInstances& DatabricksConfig::getInstances() const
{
   return instances_;
}

Error DatabricksConfig::setInstanceAuthenticated(const std::string& url,
                                                 const std::string& username,
                                                 bool isAuthenticated)
{
   const auto it = std::find_if(instances_.begin(),
                                instances_.end(),
                                [&url](const DatabricksInstance& instance)
                                { return instance.url == url; });
   if (it == instances_.end())
      return systemError(boost::system::errc::no_such_file_or_directory,
                         "Databricks instance not found",
                         ERROR_LOCATION);

   // The authenticated map is the only shared object in the DatabricksConfig
   // that may be modified by multiple threads, so we need locking here
   boost::unique_lock<boost::shared_mutex> lock(rw_mutex);
   authenticated_[url][username] = isAuthenticated;
   return Success();
}

core::json::Array DatabricksConfig::toJson(const std::string& username) const
{
   boost::shared_lock<boost::shared_mutex> lock(rw_mutex);
   core::json::Array out;
   for (const auto& instance : instances_)
   {
      json::Object instanceJson = instance.toJson(username);
      auto instanceIt = authenticated_.find(instance.url);
      if (instanceIt != authenticated_.end()) {
         auto it = instanceIt->second.find(username);
         if (it != instanceIt->second.end())
            instanceJson["authenticated"] = it->second;
         else
            instanceJson["authenticated"] = false;
      }
      else
         instanceJson["authenticated"] = false;
         
      out.push_back(instanceJson);
   }
   return out;
}

Error DatabricksConfig::parseConfig()
{
   Error error = Success();
   for (const std::string& name : config_.getLevelNames(0))
   {

      if (name.empty())
      {
         error = systemError(boost::system::errc::protocol_error,
                             "Section name cannot be empty",
                             ERROR_LOCATION);
         break;
      }

      std::vector<ConfigProfile::Level> level = {{0, name}};
      std::string displayName;
      std::string url;
      std::string clientId;
      std::string clientSecret;
      error = config_.getParam(kNameParam, &displayName, level);
      if (error)
         break;

      error = config_.getParam(kUrlParam, &url, level);
      if (error)
         break;
      error = config_.getParam(kClientIdParam, &clientId, level);
      if (error)
         break;

      if (url.empty())
      {
         error = systemError(boost::system::errc::protocol_error,
                             "url param cannot be empty",
                             ERROR_LOCATION);
         break;
      }

      if (clientId.empty())
      {
         error = systemError(boost::system::errc::protocol_error,
                             "client-id param cannot be empty",
                             ERROR_LOCATION);
         break;
      }

      error = config_.getParam(kClientSecretParam, &clientSecret, level);
      if (error)
         break;

      error = addInstance(
          DatabricksInstance(name, url, clientId, clientSecret, displayName));
      if (error)
      {
         error = systemError(boost::system::errc::protocol_error,
                             "Duplicate Databricks instance found in config "
                             "for instance url: " +
                                 url,
                             ERROR_LOCATION);
         break;
      }
   }
   return error;
}

bool DatabricksConfig::exists(const DatabricksInstance& instance) const
{
   auto it = std::find(instances_.begin(), instances_.end(), instance);
   return it != instances_.end();
}

bool DatabricksConfig::validateUrlParam(const std::string& value,
                                        std::string* errorMessage)
{
   if (value.empty())
   {
      *errorMessage = "url cannot be empty";
      return false;
   }

   http::URL url(value);
   if (!url.isValid())
   {
      *errorMessage = value + " is not a valid address.";
      return false;
   }

   return true;
}

bool DatabricksConfig::validateClientIdParam(const std::string& value,
                                             std::string* errorMessage)
{
   if (value.empty())
   {
      *errorMessage = "client-id cannot be empty";
      return false;
   }

   return true;
}

} // namespace databricks
} // namespace server
} // namespace rstudio
