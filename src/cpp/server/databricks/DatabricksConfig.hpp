#ifndef SERVER_DATABRICKS_CONFIG_HPP
#define SERVER_DATABRICKS_CONFIG_HPP

#include <string>
#include <vector>
#include <functional>

#include <core/ConfigProfile.hpp>
#include <core/json/JsonRpc.hpp>
#include <shared_core/FilePath.hpp>

namespace rstudio {
namespace server {
namespace databricks {

struct OidcEndpoints
{
   std::string authUrl;
   std::string tokenUrl;
};

/**
 * @brief Represents a Databricks instance.
 *
 * This struct is used to store the information about a Databricks instance
 */
struct DatabricksInstance
{

   DatabricksInstance(
       const std::string& name = std::string(),
       const std::string& url = std::string(),
       const std::string& clientId = std::string(),
       const std::string& clientSecret = std::string(),
       const std::string& displayName = std::string(),
       const std::set<std::string>& scopes = std::set<std::string>())
       : name(name),
         url(url),
         clientId(clientId),
         clientSecret(clientSecret),
         displayName(displayName),
         scopes(scopes),
         isAzure(false)
   {
   }

   std::string name;
   std::string url;
   std::string clientId;
   std::string clientSecret;
   std::string displayName;
   std::set<std::string> scopes;
   OidcEndpoints oidcEndpoints;
   bool isAzure;

   core::json::Object toJson() const
   {
      core::json::Object out;
      out["name"] = name;
      if (!displayName.empty())
         out["display_name"] = displayName;
      out["url"] = url;
      if (!clientId.empty())
         out["client_id"] = clientId;
      if (!scopes.empty())
      {
         core::json::Array scopeArray;
         for (const auto& it : scopes)
         {
            scopeArray.push_back(it);
         }
         out["scopes"] = scopeArray;
      }
      out["auth_url"] = oidcEndpoints.authUrl;
      out["token_url"] = oidcEndpoints.tokenUrl;
      return out;
   }

   bool operator==(const DatabricksInstance& other) const
   {
      return name == other.name || url == other.url;
   }
};

/**
 * @brief Represents a set of errors that occurred while parsing a config file.
 */
class ConfigErrors
{
 public:
   ConfigErrors() = default;
   ConfigErrors(const core::Error& error) { errors.push_back(error); }
   void addError(const core::Error& error) { errors.push_back(error); }

   explicit operator bool() const { return !errors.empty(); }

   const std::vector<core::Error>& getErrors() const { return errors; }

 private:
   std::vector<core::Error> errors;
};

using DatabricksInstances = std::vector<DatabricksInstance>;

/**
 * @brief Function that determines if a Databricks instance is authenticated for
 * a particular user.
 */
using AuthenticatedPredicate = std::function<bool(
    const DatabricksInstance& instance)>;

/**
 * @brief Function that configures the OAuth URLs for a Databricks instance.
 */
using ConfigureOidcEndpointsOperation =
    std::function<OidcEndpoints(DatabricksInstance& instance)>;

class DatabricksConfig
{

 public:
   DatabricksConfig();
   ~DatabricksConfig() = default;

   ConfigErrors load(const core::FilePath& filePath);
   ConfigErrors load(const std::string& configString);
   void clear();

   // NOTE: this is not thread-safe, so should only be called during
   // initialization
   core::Error addInstance(DatabricksInstance& instance);
   void configureOidcEndpoints(
       ConfigureOidcEndpointsOperation configureOidcEndpoints);
   bool getInstanceScopes(const std::string& issuer,
                          std::string* pScopes) const;
   const DatabricksInstances& getInstances() const;
   core::json::Array toJson(AuthenticatedPredicate isInstanceAuthenticated) const;

 private:
   ConfigErrors parseConfig();
   bool exists(const DatabricksInstance& instance) const;
   bool validateUrlParam(const std::string& value, std::string* errorMessage);
   bool validateClientIdParam(const std::string& value,
                              std::string* errorMessage);
   core::ConfigProfile config_;
   DatabricksInstances instances_;
};

} // namespace databricks
} // namespace server
} // namespace rstudio

#endif
