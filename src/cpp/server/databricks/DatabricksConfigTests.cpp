#include <iostream>
#include <thread>

#include <tests/TestThat.hpp>
#include "DatabricksConfig.hpp"

namespace rstudio {
namespace server {
namespace databricks {

test_context("Databricks Config Tests")
{
   test_that("Valid Configuration")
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
      expect_true(!errors);
      const auto& instances = config.getInstances();
      expect_true(instances.size() == expectedInstances.size());
      auto it = instances.begin();
      auto expectedIt = expectedInstances.begin();
      for (; it != instances.end() && expectedIt != expectedInstances.end();
           ++it, ++expectedIt)
      {
         // check each value of the instance
         expect_true(it->name == expectedIt->name);
         expect_true(it->url == expectedIt->url);
         expect_true(it->clientId == expectedIt->clientId);
         expect_true(it->clientSecret == expectedIt->clientSecret);
      }
   }

   test_that("Invalid Configuration (bad param)")
   {
      std::string testConfig = R"(
[aws]
url=https://my-databricks-instance.com
client-id=45e11c54-4ba1-44a9-8868-967ff7038d53
bad-param=something
)";

      DatabricksConfig config;
      const auto errors = config.load(testConfig);
      expect_true(errors);
   }

   test_that("Invalid Configuration (missing url param)")
   {
      std::string testConfig = R"(
[aws]
client-id=45e11c54-4ba1-44a9-8868-967ff7038d53
)";

      DatabricksConfig config;
      const auto errors = config.load(testConfig);
      expect_true(errors);
   }

   test_that("Test invalid url")
   {
      std::string testConfig = R"(
[aws]
url=invalid-url
client-id=45e11c54-4ba1-44a9-8868-967ff7038d53
)";

      DatabricksConfig config;
      const auto errors = config.load(testConfig);
      expect_true(errors);
   }

   test_that("Invalid Configuration (missing client id)")
   {
      std::string testConfig = R"(
[aws]
url=https://my-databricks-instance.com
)";

      DatabricksConfig config;
      const auto errors = config.load(testConfig);
      expect_true(errors);
   }

   test_that("Test duplicate names")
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
      expect_true(errors);
   }

   test_that("Test duplicate urls")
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
      expect_true(errors);
   }

   test_that("Can set instance authenticated for a particular user")
   {
      std::string testConfig = R"(
[aws]
url=https://my-databricks-instance.com
client-id=45e11c54-4ba1-44a9-8868-967ff7038d53
)";

      DatabricksConfig config;
      const auto errors = config.load(testConfig);
      expect_true(!errors);
      const auto& instances = config.getInstances();
      expect_true(instances.size() == 1);
      core::json::Array out =
          config.toJson([](const DatabricksInstance& instance)
                        { return instance.name == "aws"; });
      expect_true(out.getSize() == 1);
      core::json::Object obj = out[0].getObject();
      expect_true(obj["authenticated"].isBool());
      expect_true(obj["authenticated"].getBool());
   }

   test_that("Can set a display name")
   {
      std::string testConfig = R"(
[aws]
url=https://my-databricks-instance.com
name=My Databricks Instance
client-id=45e11c54-4ba1-44a9-8868-967ff7038d53
)";

      DatabricksConfig config;
      const auto errors = config.load(testConfig);    
      expect_true(!errors);
      const auto& instances = config.getInstances();
      expect_true(instances.size() == 1);
      auto it = instances.begin();
      expect_true(it->displayName == "My Databricks Instance");

      // check json output
      core::json::Array out =
          config.toJson([](const DatabricksInstance& instance)
                        { return false; });
      expect_true(out.getSize() == 1);
      core::json::Object obj = out[0].getObject();
      expect_true(obj["display_name"].isString());
      expect_true(obj["display_name"].getString() == "My Databricks Instance");
   }

   test_that("Add an instance")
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
      expect_true(!errors);
      DatabricksInstance instance("gcp",
                                  "https://my-databricks-instance3.com",
                                  "9c17476e-93e3-4351-bf48-afdebf4f3327",
                                  "8f0d1e4d-b8f4-4f45-bbd2-056af2dd561f");
      auto error = config.addInstance(instance);
      expect_true(!error);
      const auto& instances = config.getInstances();
      expect_true(instances.size() == 3);
      auto it = instances.begin();
      expect_true(it->name == "aws");
      ++it;
      expect_true(it->name == "azure");
      ++it;
      expect_true(it->name == "gcp");
   }

   test_that("Unable to add instance with the same url")
   {
      std::string testConfig = R"(
[aws]
url=https://my-databricks-instance.com
client-id=45e11c54-4ba1-44a9-8868-967ff7038d53
)";

      DatabricksConfig config;
      const auto errors = config.load(testConfig);
      expect_true(!errors);
      DatabricksInstance instance("gcp",
                                  "https://my-databricks-instance.com",
                                  "9c17476e-93e3-4351-bf48-afdebf4f3327",
                                  "8f0d1e4d-b8f4-4f45-bbd2-056af2dd561f");
      auto error = config.addInstance(instance);
      expect_true(error);
   }

   test_that("Azure instance sets isAzure and scopes")
   {
      std::string testConfig = R"(
[azure]
url=https://adb-1234567890.12.azuredatabricks.net
client-id=9c17476e-93e3-4351-bf48-afdebf4f3327
)";

      DatabricksConfig config;
      const auto errors = config.load(testConfig);
      expect_true(!errors);
      const auto& instances = config.getInstances();
      expect_true(instances.size() == 1);
      auto it = instances.begin();
      expect_true(it->isAzure);
      expect_true(it->scopes.size() == 2);
      expect_true(it->scopes.count("2ff814a6-3304-4ab8-85cb-cd0e6f879c1d/user_impersonation") == 1);
      expect_true(it->scopes.count("offline_access") == 1);
   }

   test_that("Azure instance sets isAzure and scopes (databricks.azure.cn)")
   {
      std::string testConfig = R"(
[azure]
url=https://adb-1234567890.12.databricks.azure.cn
client-id=9c17476e-93e3-4351-bf48-afdebf4f3327
)";

      DatabricksConfig config;
      const auto errors = config.load(testConfig);
      expect_true(!errors);
      const auto& instances = config.getInstances();
      expect_true(instances.size() == 1);
      auto it = instances.begin();
      expect_true(it->isAzure);
      expect_true(it->scopes.size() == 2);
      expect_true(it->scopes.count("2ff814a6-3304-4ab8-85cb-cd0e6f879c1d/user_impersonation") == 1);
      expect_true(it->scopes.count("offline_access") == 1);
   }

   test_that("Azure instance sets isAzure and scopes (databricks.azure.us)")
   {
      std::string testConfig = R"(
[azure]
url=https://adb-1234567890.12.databricks.azure.us
client-id=9c17476e-93e3-4351-bf48-afdebf4f3327
)";

      DatabricksConfig config;
      const auto errors = config.load(testConfig);
      expect_true(!errors);
      const auto& instances = config.getInstances();
      expect_true(instances.size() == 1);
      auto it = instances.begin();
      expect_true(it->isAzure);
      expect_true(it->scopes.size() == 2);
      expect_true(it->scopes.count("2ff814a6-3304-4ab8-85cb-cd0e6f879c1d/user_impersonation") == 1);
      expect_true(it->scopes.count("offline_access") == 1);
   }

   test_that("Can return serialized scopes for Azure instance")
   {
      std::string testConfig = R"(
[azure]
url=https://adb-1234567890.12.azuredatabricks.net
client-id=9c17476e-93e3-4351-bf48-afdebf4f3327
)";

      DatabricksConfig config;
      const auto errors = config.load(testConfig);
      expect_true(!errors);
      std::string scopes;
      auto hasScopes = config.getInstanceScopes("https://adb-1234567890.12.azuredatabricks.net/oidc", &scopes);
      expect_true(hasScopes);
      expect_true(scopes == "2ff814a6-3304-4ab8-85cb-cd0e6f879c1d/user_impersonation");
   }

   test_that("Can return serialized scopes for non Azure instance")
   {
      std::string testConfig = R"(
[aws]
url=https://my-databricks-instance.com
client-id=45e11c54-4ba1-44a9-8868-967ff7038d53
)";

      DatabricksConfig config;
      const auto errors = config.load(testConfig);
      expect_true(!errors);
      std::string scopes;
      auto hasScopes = config.getInstanceScopes("https://my-databricks-instance.com/oidc", &scopes);
      expect_true(hasScopes);
      expect_true(scopes == "all-apis offline_access");
   }

   test_that("Can configure oidc endpoints for instance")
   {
      std::string testConfig = R"(
[azure]
url=https://adb-1234567890.12.azuredatabricks.net
client-id=9c17476e-93e3-4351-bf48-afdebf4f3327
)";

      DatabricksConfig config;
      const auto errors = config.load(testConfig);
      expect_true(!errors);
      const auto& instances = config.getInstances();
      expect_true(instances.size() == 1);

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
      expect_true(it->oidcEndpoints.authUrl == "https://login.microsoftonline.com/common/oauth2/v2.0/authorize");
      expect_true(it->oidcEndpoints.tokenUrl == "https://login.microsoftonline.com/common/oauth2/v2.0/token");
   }

   test_that("Test toJson()")
   {
      std::string testConfig = R"(
[aws]
url=https://my-databricks-instance.com
client-id=45e11c54-4ba1-44a9-8868-967ff7038d53
)";

      DatabricksConfig config;
      const auto errors = config.load(testConfig);
      expect_true(!errors);
      core::json::Array out =
          config.toJson([](const DatabricksInstance& instance)
                        { return instance.name == "aws"; });
      expect_true(out.getSize() == 1);
      core::json::Object obj = out[0].getObject();
      expect_true(obj["name"].isString());
      expect_true(obj["name"].getString() == "aws");
      expect_true(obj["url"].isString());
      expect_true(obj["url"].getString() ==
                  "https://my-databricks-instance.com");
      expect_true(obj["authenticated"].isBool());
      expect_true(obj["authenticated"].getBool());
      expect_true(obj["client_id"].isString());
      expect_true(obj["client_id"].getString() ==
                  "45e11c54-4ba1-44a9-8868-967ff7038d53");
      
      out = config.toJson([](const DatabricksInstance& instance)
                        { return false; });
      expect_true(out.getSize() == 1);
      core::json::Object obj2 = out[0].getObject();
      expect_true(obj2["authenticated"].isBool());
      expect_true(!obj2["authenticated"].getBool());
   }

   test_that("Test concurrency of setting authenticated and toJson")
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
      expect_true(!errors);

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
            expect_true(out.getSize() == 2);
            core::json::Object obj = out[0].getObject();
            expect_true(obj["authenticated"].isBool());
            expect_true(obj["authenticated"].getBool() == isAuthenticated);
            // check that the second instance is always unauthenticated
            core::json::Object obj2 = out[1].getObject();
            expect_true(obj2["authenticated"].isBool());
            expect_true(!obj2["authenticated"].getBool());
         }));
      }

      // wait for threads to finish
      for (auto& t : threads)
      {
         t.join();
      }
   }
}

} // namespace databricks
} // namespace server
} // namespace rstudio
