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
      core::Error error = config.load(testConfig);
      if (error)
      {
         std::cout << error.asString() << std::endl;
      }
      expect_true(!error);
      const auto& instances = config.getInstances();
      expect_true(!error);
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
      core::Error error = config.load(testConfig);
      expect_true(error);
   }

   test_that("Invalid Configuration (missing url param)")
   {
      std::string testConfig = R"(
[aws]
client-id=45e11c54-4ba1-44a9-8868-967ff7038d53
)";

      DatabricksConfig config;
      core::Error error = config.load(testConfig);
      expect_true(error);
   }

   test_that("Test invalid url")
   {
      std::string testConfig = R"(
[aws]
url=invalid-url
client-id=45e11c54-4ba1-44a9-8868-967ff7038d53
)";

      DatabricksConfig config;
      core::Error error = config.load(testConfig);
      expect_true(error);
   }

   test_that("Invalid Configuration (missing client id)")
   {
      std::string testConfig = R"(
[aws]
url=https://my-databricks-instance.com
)";

      DatabricksConfig config;
      core::Error error = config.load(testConfig);
      expect_true(error);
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
      core::Error error = config.load(testConfig);
      expect_true(error);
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
      core::Error error = config.load(testConfig);
      expect_true(error);
   }

   test_that("Can set instance authenticated for a particular user")
   {
      std::string testConfig = R"(
[aws]
url=https://my-databricks-instance.com
client-id=45e11c54-4ba1-44a9-8868-967ff7038d53
)";

      DatabricksConfig config;
      core::Error error = config.load(testConfig);
      expect_true(!error);
      error = config.setInstanceAuthenticated("https://my-databricks-instance.com", "user1", true);
      expect_true(!error);
      const auto& instances = config.getInstances();
      expect_true(instances.size() == 1);
      core::json::Array out = config.toJson("user1");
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
      core::Error error = config.load(testConfig);
      if(error)
      {
         std::cout << error.asString() << std::endl;
      }
      expect_true(!error);
      const auto& instances = config.getInstances();
      expect_true(instances.size() == 1);
      auto it = instances.begin();
      expect_true(it->displayName == "My Databricks Instance");

      // check json output
      core::json::Array out = config.toJson("user1");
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
      core::Error error = config.load(testConfig);
      expect_true(!error);
      DatabricksInstance instance("gcp",
                                  "https://my-databricks-instance3.com",
                                  "9c17476e-93e3-4351-bf48-afdebf4f3327",
                                  "8f0d1e4d-b8f4-4f45-bbd2-056af2dd561f");
      error = config.addInstance(instance);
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
      core::Error error = config.load(testConfig);
      expect_true(!error);
      DatabricksInstance instance("gcp",
                                  "https://my-databricks-instance.com",
                                  "9c17476e-93e3-4351-bf48-afdebf4f3327",
                                  "8f0d1e4d-b8f4-4f45-bbd2-056af2dd561f");
      error = config.addInstance(instance);
      expect_true(error);
   }

   test_that("Test toJson()")
   {
      std::string testConfig = R"(
[aws]
url=https://my-databricks-instance.com
client-id=45e11c54-4ba1-44a9-8868-967ff7038d53
)";

      DatabricksConfig config;
      core::Error error = config.load(testConfig);
      expect_true(!error);
      error = config.setInstanceAuthenticated(
          "https://my-databricks-instance.com", "user1", true);
      expect_true(!error);
      core::json::Array out = config.toJson("user1");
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
      
      out = config.toJson("user2");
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
      core::Error error = config.load(testConfig);
      expect_true(!error);

      std::vector<std::thread> threads;
      for (int i = 0; i < 100; ++i)
      {
         threads.push_back(std::thread([&config, i]() {
            std::string username = "user" + std::to_string(i);
            // Alternate between authenticated and unauthenticated
            bool authenticate = i % 2 == 1;
            core::Error error = config.setInstanceAuthenticated(
                "https://my-databricks-instance.com", username, authenticate);
            expect_true(!error);
            core::json::Array out = config.toJson(username);
            expect_true(out.getSize() == 2);
            core::json::Object obj = out[0].getObject();
            expect_true(obj["authenticated"].isBool());
            expect_true(obj["authenticated"].getBool() == authenticate);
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
