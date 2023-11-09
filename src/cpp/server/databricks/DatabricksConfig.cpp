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

ConfigErrors DatabricksConfig::load(const FilePath& filePath)
{
   auto error = config_.load(filePath);
   if (error)
      return ConfigErrors(error);
   return parseConfig();
}

ConfigErrors DatabricksConfig::load(const std::string& configString)
{
   Error error = config_.parseString(configString);
   if (error)
      return ConfigErrors(error);
   return parseConfig();
}

void DatabricksConfig::clear()
{
   instances_.clear();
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

core::json::Array DatabricksConfig::toJson(
    AuthenticatedPredicate isInstanceAuthenticated) const
{
   core::json::Array out;
   for (const auto& instance : instances_)
   {
      json::Object instanceJson = instance.toJson();
      instanceJson["authenticated"] = isInstanceAuthenticated(instance);       
      out.push_back(instanceJson);
   }
   return out;
}

ConfigErrors DatabricksConfig::parseConfig()
{
   ConfigErrors errors;
   for (const std::string& name : config_.getLevelNames(0))
   {

      if (name.empty())
         errors.addError(systemError(boost::system::errc::protocol_error,
                             "Section name cannot be empty",
                             ERROR_LOCATION));

      std::vector<ConfigProfile::Level> level = {{0, name}};
      std::string displayName;
      std::string url;
      std::string clientId;
      std::string clientSecret;
      Error error = config_.getParam(kNameParam, &displayName, level);
      if (error)
         errors.addError(error);

      error = config_.getParam(kUrlParam, &url, level);
      if (error)
         errors.addError(error);
      error = config_.getParam(kClientIdParam, &clientId, level);
      if (error)
         errors.addError(error);

      if (url.empty())
         errors.addError(systemError(boost::system::errc::protocol_error,
                             "url param cannot be empty",
                             ERROR_LOCATION));

      if (clientId.empty())
         errors.addError(systemError(boost::system::errc::protocol_error,
                             "client-id param cannot be empty",
                             ERROR_LOCATION));

      error = config_.getParam(kClientSecretParam, &clientSecret, level);
      if (error)
         errors.addError(error);

      error = addInstance(
          DatabricksInstance(name, url, clientId, clientSecret, displayName));
      if (error)
          errors.addError(systemError(boost::system::errc::protocol_error,
                             "Duplicate Databricks instance found in config "
                             "for instance url: " +
                                 url,
                             ERROR_LOCATION));
   }
   return errors;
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
