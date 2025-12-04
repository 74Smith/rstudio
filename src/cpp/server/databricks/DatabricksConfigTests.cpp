#include <iostream>
#include <thread>

#include <gtest/gtest.h>
#include "DatabricksConfig.hpp"

namespace rstudio {
namespace server {
namespace databricks {

TEST(DatabricksConfigTest, ValidConfiguration)
{
   std::vector<DatabricksInstance> expectedInstances = {
       DatabricksInstance("aws",
                          "https://my-databricks-instance.com",
                          "45e11c54-4ba1-44a9-8868-967ff7038d53",
                          "89f82827-cf97-4a89-a326-ec1c5304bf0f"),
       DatabricksInstance("azure",
                          "https://my-databricks-instance2.com",
                          "9c17476e-93e3-4351-bf48-afdebf4f3327",
                          "8f0d1e4d-b8f4-4f45-bbd2-056af2dd561f")};

   std::string testConfig = R"(
[aws]
url=https://my-databricks-instance.com
client-id=45e11c54-4ba1-44a9-8868-967ff7038d53
client-secret=89f82827-cf97-4a89-a326-ec1c5304bf0f

[azure]
url=https://my-databricks-instance2.com
client-id=9c17476e-93e3-4351-bf48-afdebf4f3327
client-secret=8f0d1e4d-b8f4-4f45-bbd2-056af2dd561f
)";

   DatabricksConfig config;
   const auto errors = config.load(testConfig);
   EXPECT_TRUE(!errors);
   const auto& instances = config.getInstances();
   EXPECT_TRUE(instances.size() == expectedInstances.size());
   auto it = instances.begin();
   auto expectedIt = expectedInstances.begin();
   for (; it != instances.end() && expectedIt != expectedInstances.end();
        ++it, ++expectedIt)
   {
      // check each value of the instance
      EXPECT_TRUE(it->name == expectedIt->name);
      EXPECT_TRUE(it->url == expectedIt->url);
      EXPECT_TRUE(it->clientId == expectedIt->clientId);
      EXPECT_TRUE(it->clientSecret == expectedIt->clientSecret);
   }
}

TEST(DatabricksConfigTest, InvalidConfigurationWithBadParam)
{
   std::string testConfig = R"(
[aws]
url=https://my-databricks-instance.com
client-id=45e11c54-4ba1-44a9-8868-967ff7038d53
bad-param=something
)";

   DatabricksConfig config;
   const auto errors = config.load(testConfig);
   EXPECT_TRUE(errors);
}

TEST(DatabricksConfigTest, InvalidConfigurationWithMissingUrlParam)
{
   std::string testConfig = R"(
[aws]
client-id=45e11c54-4ba1-44a9-8868-967ff7038d53
)";

   DatabricksConfig config;
   const auto errors = config.load(testConfig);
   EXPECT_TRUE(errors);
}

TEST(DatabricksConfigTest, InvalidUrl)
{
   std::string testConfig = R"(
[aws]
url=invalid-url
client-id=45e11c54-4ba1-44a9-8868-967ff7038d53
)";

   DatabricksConfig config;
   const auto errors = config.load(testConfig);
   EXPECT_TRUE(errors);
}

TEST(DatabricksConfigTest, InvalidConfigurationWithMissingClientId)
{
   std::string testConfig = R"(
[aws]
url=https://my-databricks-instance.com
)";

   DatabricksConfig config;
   const auto errors = config.load(testConfig);
   EXPECT_TRUE(errors);
}

TEST(DatabricksConfigTest, DuplicateNames)
{
   std::string testConfig = R"(
[aws]
url=https://my-databricks-instance.com
client-id=45e11c54-4ba1-44a9-8868-967ff7038d53

[aws]
url=https://my-databricks-instance2.com
client-id=9c17476e-93e3-4351-bf48-afdebf4f3327
)";

   DatabricksConfig config;
   const auto errors = config.load(testConfig);
   EXPECT_TRUE(errors);
}

TEST(DatabricksConfigTest, DuplicateUrls)
{
   std::string testConfig = R"(
[aws]
url=https://my-databricks-instance.com
client-id=45e11c54-4ba1-44a9-8868-967ff7038d53

[azure]
url=https://my-databricks-instance.com
client-id=9c17476e-93e3-4351-bf48-afdebf4f3327
)";

   DatabricksConfig config;
   const auto errors = config.load(testConfig);
   EXPECT_TRUE(errors);
}

TEST(DatabricksConfigTest, CanSetInstanceAuthenticatedForUser)
{
   std::string testConfig = R"(
[aws]
url=https://my-databricks-instance.com
client-id=45e11c54-4ba1-44a9-8868-967ff7038d53
)";

   DatabricksConfig config;
   const auto errors = config.load(testConfig);
   EXPECT_TRUE(!errors);
   const auto& instances = config.getInstances();
   EXPECT_TRUE(instances.size() == 1);
   core::json::Array out =
       config.toJson([](const DatabricksInstance& instance)
                     { return instance.name == "aws"; });
   EXPECT_TRUE(out.getSize() == 1);
   core::json::Object obj = out[0].getObject();
   EXPECT_TRUE(obj["authenticated"].isBool());
   EXPECT_TRUE(obj["authenticated"].getBool());
}

TEST(DatabricksConfigTest, CanSetDisplayName)
{
   std::string testConfig = R"(
[aws]
url=https://my-databricks-instance.com
name=My Databricks Instance
client-id=45e11c54-4ba1-44a9-8868-967ff7038d53
)";

   DatabricksConfig config;
   const auto errors = config.load(testConfig);    
   EXPECT_TRUE(!errors);
   const auto& instances = config.getInstances();
   EXPECT_TRUE(instances.size() == 1);
   auto it = instances.begin();
   EXPECT_TRUE(it->displayName == "My Databricks Instance");

   // check json output
   core::json::Array out =
       config.toJson([](const DatabricksInstance& instance)
                     { return false; });
   EXPECT_TRUE(out.getSize() == 1);
   core::json::Object obj = out[0].getObject();
   EXPECT_TRUE(obj["display_name"].isString());
   EXPECT_TRUE(obj["display_name"].getString() == "My Databricks Instance");
}

TEST(DatabricksConfigTest, AddInstance)
{
   std::string testConfig = R"(
[aws]
url=https://my-databricks-instance.com
client-id=45e11c54-4ba1-44a9-8868-967ff7038d53

[azure]
url=https://my-databricks-instance2.com
client-id=9c17476e-93e3-4351-bf48-afdebf4f3327
)";

   DatabricksConfig config;
   const auto errors = config.load(testConfig);
   EXPECT_TRUE(!errors);
   DatabricksInstance instance("gcp",
                               "https://my-databricks-instance3.com",
                               "9c17476e-93e3-4351-bf48-afdebf4f3327",
                               "8f0d1e4d-b8f4-4f45-bbd2-056af2dd561f");
   auto error = config.addInstance(instance);
   EXPECT_TRUE(!error);
   const auto& instances = config.getInstances();
   EXPECT_TRUE(instances.size() == 3);
   auto it = instances.begin();
   EXPECT_TRUE(it->name == "aws");
   ++it;
   EXPECT_TRUE(it->name == "azure");
   ++it;
   EXPECT_TRUE(it->name == "gcp");
}

TEST(DatabricksConfigTest, CannotAddInstanceWithSameUrl)
{
   std::string testConfig = R"(
[aws]
url=https://my-databricks-instance.com
client-id=45e11c54-4ba1-44a9-8868-967ff7038d53
)";

   DatabricksConfig config;
   const auto errors = config.load(testConfig);
   EXPECT_TRUE(!errors);
   DatabricksInstance instance("gcp",
                               "https://my-databricks-instance.com",
                               "9c17476e-93e3-4351-bf48-afdebf4f3327",
                               "8f0d1e4d-b8f4-4f45-bbd2-056af2dd561f");
   auto error = config.addInstance(instance);
   EXPECT_TRUE(error);
}

TEST(DatabricksConfigTest, AzureInstanceSetsIsAzureAndScopes)
{
   std::string testConfig = R"(
[azure]
url=https://adb-1234567890.12.azuredatabricks.net
client-id=9c17476e-93e3-4351-bf48-afdebf4f3327
)";

   DatabricksConfig config;
   const auto errors = config.load(testConfig);
   EXPECT_TRUE(!errors);
   const auto& instances = config.getInstances();
   EXPECT_TRUE(instances.size() == 1);
   auto it = instances.begin();
   EXPECT_TRUE(it->isAzure);
   EXPECT_TRUE(it->scopes.size() == 2);
   EXPECT_TRUE(it->scopes.count("2ff814a6-3304-4ab8-85cb-cd0e6f879c1d/user_impersonation") == 1);
   EXPECT_TRUE(it->scopes.count("offline_access") == 1);
}

TEST(DatabricksConfigTest, AzureInstanceSetsIsAzureAndScopesAzureCn)
{
   std::string testConfig = R"(
[azure]
url=https://adb-1234567890.12.databricks.azure.cn
client-id=9c17476e-93e3-4351-bf48-afdebf4f3327
)";

   DatabricksConfig config;
   const auto errors = config.load(testConfig);
   EXPECT_TRUE(!errors);
   const auto& instances = config.getInstances();
   EXPECT_TRUE(instances.size() == 1);
   auto it = instances.begin();
   EXPECT_TRUE(it->isAzure);
   EXPECT_TRUE(it->scopes.size() == 2);
   EXPECT_TRUE(it->scopes.count("2ff814a6-3304-4ab8-85cb-cd0e6f879c1d/user_impersonation") == 1);
   EXPECT_TRUE(it->scopes.count("offline_access") == 1);
}

TEST(DatabricksConfigTest, AzureInstanceSetsIsAzureAndScopesAzureUs)
{
   std::string testConfig = R"(
[azure]
url=https://adb-1234567890.12.databricks.azure.us
client-id=9c17476e-93e3-4351-bf48-afdebf4f3327
)";

   DatabricksConfig config;
   const auto errors = config.load(testConfig);
   EXPECT_TRUE(!errors);
   const auto& instances = config.getInstances();
   EXPECT_TRUE(instances.size() == 1);
   auto it = instances.begin();
   EXPECT_TRUE(it->isAzure);
   EXPECT_TRUE(it->scopes.size() == 2);
   EXPECT_TRUE(it->scopes.count("2ff814a6-3304-4ab8-85cb-cd0e6f879c1d/user_impersonation") == 1);
   EXPECT_TRUE(it->scopes.count("offline_access") == 1);
}

TEST(DatabricksConfigTest, CanConfigureOidcEndpointsForInstance)
{
   std::string testConfig = R"(
[azure]
url=https://adb-1234567890.12.azuredatabricks.net
client-id=9c17476e-93e3-4351-bf48-afdebf4f3327
)";

   DatabricksConfig config;
   const auto errors = config.load(testConfig);
   EXPECT_TRUE(!errors);
   const auto& instances = config.getInstances();
   EXPECT_TRUE(instances.size() == 1);

   // configure oidc endpoints
   config.configureOidcEndpoints(
       [](const DatabricksInstance& instance)
       {
          return OidcEndpoints{
              "https://login.microsoftonline.com/common/oauth2/v2.0/"
              "authorize",
              "https://login.microsoftonline.com/common/oauth2/v2.0/token"};
       });

   auto it = instances.begin();
   EXPECT_TRUE(it->oidcEndpoints.authUrl == "https://login.microsoftonline.com/common/oauth2/v2.0/authorize");
   EXPECT_TRUE(it->oidcEndpoints.tokenUrl == "https://login.microsoftonline.com/common/oauth2/v2.0/token");
}

TEST(DatabricksConfigTest, ToJson)
{
   std::string testConfig = R"(
[aws]
url=https://my-databricks-instance.com
client-id=45e11c54-4ba1-44a9-8868-967ff7038d53
)";

   DatabricksConfig config;
   const auto errors = config.load(testConfig);
   EXPECT_TRUE(!errors);
   core::json::Array out =
       config.toJson([](const DatabricksInstance& instance)
                     { return instance.name == "aws"; });
   EXPECT_TRUE(out.getSize() == 1);
   core::json::Object obj = out[0].getObject();
   EXPECT_TRUE(obj["name"].isString());
   EXPECT_TRUE(obj["name"].getString() == "aws");
   EXPECT_TRUE(obj["url"].isString());
   EXPECT_TRUE(obj["url"].getString() ==
               "https://my-databricks-instance.com");
   EXPECT_TRUE(obj["authenticated"].isBool());
   EXPECT_TRUE(obj["authenticated"].getBool());
   EXPECT_TRUE(obj["client_id"].isString());
   EXPECT_TRUE(obj["client_id"].getString() ==
               "45e11c54-4ba1-44a9-8868-967ff7038d53");

   out = config.toJson([](const DatabricksInstance& instance)
                     { return false; });
   EXPECT_TRUE(out.getSize() == 1);
   core::json::Object obj2 = out[0].getObject();
   EXPECT_TRUE(obj2["authenticated"].isBool());
   EXPECT_TRUE(!obj2["authenticated"].getBool());
}

TEST(DatabricksConfigTest, ConcurrentSetAuthenticatedAndToJson)
{
   std::string testConfig = R"(
[aws]
url=https://my-databricks-instance.com
client-id=45e11c54-4ba1-44a9-8868-967ff7038d53

[azure]
url=https://my-databricks-instance2.com
client-id=9c17476e-93e3-4351-bf48-afdebf4f3327
)";

   DatabricksConfig config;
   const auto errors = config.load(testConfig);
   EXPECT_TRUE(!errors);

   std::vector<std::thread> threads;
   for (int i = 0; i < 100; ++i)
   {
      threads.push_back(std::thread([&config, i]() {
         std::string username = "user" + std::to_string(i);
         // Alternate between authenticated and unauthenticated
         bool isAuthenticated = i % 2 == 1;
         core::json::Array out = config.toJson(
             [&](const DatabricksInstance& instance)
             { return instance.name == "aws" && isAuthenticated; });
         EXPECT_TRUE(out.getSize() == 2);
         core::json::Object obj = out[0].getObject();
         EXPECT_TRUE(obj["authenticated"].isBool());
         EXPECT_TRUE(obj["authenticated"].getBool() == isAuthenticated);
         // check that the second instance is always unauthenticated
         core::json::Object obj2 = out[1].getObject();
         EXPECT_TRUE(obj2["authenticated"].isBool());
         EXPECT_TRUE(!obj2["authenticated"].getBool());
      }));
   }

   // wait for threads to finish
   for (auto& t : threads)
   {
      t.join();
   }
}

TEST(DatabricksConfigTest, TrailingSlashesAreStrippedFromWorkspaceUrls)
{
   std::string testConfig = R"(
[azure]
url=https://adb-1234567890.12.azuredatabricks.net/
client-id=9c17476e-93e3-4351-bf48-afdebf4f3327
)";

   DatabricksConfig config;
   const auto errors = config.load(testConfig);
   EXPECT_TRUE(!errors);
   const auto& instances = config.getInstances();
   EXPECT_TRUE(instances.size() == 1);
   auto it = instances.begin();
   EXPECT_TRUE(it->url == "https://adb-1234567890.12.azuredatabricks.net");
}

} // namespace databricks
} // namespace server
} // namespace rstudio