#include "DatabricksConfig.hpp"

#include <boost/algorithm/string.hpp>

#include <core/http/URL.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace databricks {

static constexpr const char* kNameParam = "name";
static constexpr const char* kUrlParam = "url";
static constexpr const char* kClientIdParam = "client-id";
static constexpr const char* kClientSecretParam = "client-secret";
// The following programmatic ID is the same for all Azure Databricks
// instances, see:
// https://learn.microsoft.com/en-us/azure/databricks/dev-tools/app-aad-token#get-microsoft-entra-id-tokens-by-using-a-web-browser-and-curl
static constexpr const char* kAzureDatabricksUserImpersonationScope =
    "2ff814a6-3304-4ab8-85cb-cd0e6f879c1d/user_impersonation";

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

Error DatabricksConfig::addInstance(DatabricksInstance& instance)
{
   if (exists(instance))
      return systemError(
          boost::system::errc::protocol_error,
          "Duplicate Databricks instance found in config for instance url: " +
              instance.url,
          ERROR_LOCATION);

   // If instance.url has .azuredatabricks.net, .databricks.azure.cn, or
   // .databricks.azure.us, then we need to use Azure's user impersonation
   // scope.
   if (instance.url.find(".azuredatabricks.net") != std::string::npos ||
       instance.url.find(".databricks.azure.cn") != std::string::npos ||
       instance.url.find(".databricks.azure.us") != std::string::npos)
   {
      instance.scopes.insert(kAzureDatabricksUserImpersonationScope);
      instance.isAzure = true;
   }
   else
   {
      instance.scopes.insert("all-apis");
   }
   instance.scopes.insert("offline_access");

   instances_.push_back(instance);
   return Success();
}

void DatabricksConfig::configureOidcEndpoints(
    ConfigureOidcEndpointsOperation configureOidcEndpoints)
{
   for (auto& instance : instances_)
   {
      instance.oidcEndpoints = configureOidcEndpoints(instance);
   }
}

bool DatabricksConfig::getInstanceScopes(const std::string& issuer,
                                         std::string* pScopes) const
{

   auto it = std::find_if(instances_.begin(),
                          instances_.end(),
                          [&issuer](const DatabricksInstance& instance)
                          { return instance.url + "/oidc" == issuer; });
   if (it == instances_.end())
   {
      return false;
   }
   // We need to treat Azure instances differently, since Databricks Azure
   // tokens returned from Azure do not include "offline_access" in the returned
   // scopes.
   if (it->isAzure)
      *pScopes = kAzureDatabricksUserImpersonationScope;
   else
      *pScopes = boost::algorithm::join(it->scopes, " ");
   
   return true;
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

      auto instance =
          DatabricksInstance(name, url, clientId, clientSecret, displayName);
      error = addInstance(instance);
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
