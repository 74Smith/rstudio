#ifndef SERVER_DATABRICKS_CONFIG_HPP
#define SERVER_DATABRICKS_CONFIG_HPP

#include <string>
#include <vector>
#include <unordered_map>

#include <boost/thread/shared_mutex.hpp>

#include <core/ConfigProfile.hpp>
#include <core/json/JsonRpc.hpp>
#include <shared_core/FilePath.hpp>

namespace rstudio {
namespace server {
namespace databricks {

using Username = std::string;
using DatabricksUrl = std::string;
using DatabricksAuthenticatedMap =
    std::unordered_map<DatabricksUrl, std::unordered_map<Username, bool>>;

// Data structure for RPC calls.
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
         scopes(scopes)
   {
   }

   std::string name;
   std::string url;
   std::string clientId;
   std::string clientSecret;
   std::string displayName;

   std::set<std::string> scopes;

   core::json::Object toJson(const std::string& username) const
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
      return out;
   }

   bool operator==(const DatabricksInstance& other) const
   {
      return name == other.name || url == other.url;
   }
};

using DatabricksInstances = std::vector<DatabricksInstance>;

class DatabricksConfig
{

 public:
   DatabricksConfig();
   ~DatabricksConfig() = default;

   core::Error load(const core::FilePath& filePath);
   core::Error load(const std::string& configString);

   core::Error setInstanceAuthenticated(const std::string& url,
                                        const std::string& username,
                                        bool isAuthenticated);

   // NOTE: this is not thread-safe, so should only be called during initialization
   core::Error addInstance(const DatabricksInstance& instance);
   const DatabricksInstances& getInstances() const;
   core::json::Array toJson(const std::string& username) const;

 private:
   core::Error parseConfig();
   bool exists(const DatabricksInstance& instance) const;
   bool validateUrlParam(const std::string& value, std::string* errorMessage);
   bool validateClientIdParam(const std::string& value,
                              std::string* errorMessage);
   core::ConfigProfile config_;
   DatabricksInstances instances_;
   DatabricksAuthenticatedMap authenticated_;
   mutable boost::shared_mutex rw_mutex;
};

} // namespace databricks
} // namespace server
} // namespace rstudio

#endif
