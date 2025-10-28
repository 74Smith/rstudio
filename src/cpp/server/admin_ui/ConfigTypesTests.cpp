/*
 * ConfigTypesTests.cpp
 *
 * Copyright (C) 2025 by Posit Software, PBC
 *
 * This file tests the auto-generated ConfigTypes classes.
 */

#include "ConfigTypes.gen.hpp"
#include "ConfigTypesErrors.hpp"
#include <tests/TestThat.hpp>

#include <shared_core/json/Json.hpp>

using namespace rstudio::core;
using namespace rstudio::core::json;
using namespace rstudio::server::admin_ui;
using namespace rstudio::server::admin_ui::config;

namespace rstudio {
namespace server {
namespace admin_ui {
namespace tests {

TEST_CASE("ConfigTypes")
{
   SECTION("JSON Parsing Errors")
   {
      SECTION("Invalid JSON syntax")
      {
         Config config;
         std::string invalidJson = "{ invalid json }";
         Error error = config.parseFromJson(invalidJson);
         REQUIRE(error);
      }

      SECTION("Non-object root JSON")
      {
         Config config;
         std::string arrayJson = "[]";
         Error error = config.parseFromJson(arrayJson);
         REQUIRE(error);
         CHECK(error.getCode() == errc::JsonNotObject);
      }

      SECTION("Sections not array")
      {
         Config config;
         std::string badSectionsJson = R"({"key": "root", "sections": "not-an-array"})";
         Error error = config.parseFromJson(badSectionsJson);
         REQUIRE(error);
         CHECK(error.getCode() == errc::SectionsNotArray);
      }

      SECTION("Section not object")
      {
         Config config;
         std::string badSectionJson = R"({"key": "root", "sections": ["not-an-object"]})";
         Error error = config.parseFromJson(badSectionJson);
         REQUIRE(error);
         CHECK(error.getCode() == errc::SectionNotObject);
      }

      SECTION("Section missing key")
      {
         Config config;
         std::string noKeyJson = R"({"key":"root","sections": [{}]})";
         Error error = config.parseFromJson(noKeyJson);
         REQUIRE(error);
         CHECK(error.getCode() == errc::SectionMissingKey);
      }

      SECTION("Section key not string")
      {
         Config config;
         std::string badKeyJson = R"({"key": "root", "sections": [{"key": 123}]})";
         Error error = config.parseFromJson(badKeyJson);
         REQUIRE(error);
         CHECK(error.getCode() == errc::SectionKeyNotString);
      }

      SECTION("Fields not array")
      {
         Config config;
         std::string badFieldsJson = R"({
            "key": "root",
            "sections": [{
               "key": "workbench",
               "sections": [{
                  "key": "database",
                  "sections": [{
                     "key": "internalDatabase",
                     "fields": "not-an-array"
                  }]
               }]
            }]
         })";
         Error error = config.parseFromJson(badFieldsJson);
         REQUIRE(error);
         CHECK(error.getCode() == errc::FieldsNotArray);
      }

      SECTION("Field not object")
      {
         Config config;
         std::string badFieldJson = R"({
            "key": "root",
            "sections": [{
               "key": "workbench",
               "sections": [{
                  "key": "database",
                  "sections": [{
                     "key": "internalDatabase",
                     "fields": ["not-an-object"]
                  }]
               }]
            }]
         })";
         Error error = config.parseFromJson(badFieldJson);
         REQUIRE(error);
         CHECK(error.getCode() == errc::FieldNotObject);
      }

      SECTION("Field missing key")
      {
         Config config;
         std::string noFieldKeyJson = R"({
            "key": "root",
            "sections": [{
               "key": "workbench",
               "sections": [{
                  "key": "database",
                  "sections": [{
                     "key": "internalDatabase",
                     "fields": [{"value": "test"}]
                  }]
               }]
            }]
         })";
         Error error = config.parseFromJson(noFieldKeyJson);
         REQUIRE(error);
         CHECK(error.getCode() == errc::FieldMissingKey);
      }

      SECTION("Field missing value")
      {
         Config config;
         std::string noValueJson = R"({
            "key": "root",
            "sections": [{
               "key": "workbench",
               "sections": [{
                  "key": "database",
                  "sections": [{
                     "key": "internalDatabase",
                     "fields": [{"key": "provider"}]
                  }]
               }]
            }]
         })";
         Error error = config.parseFromJson(noValueJson);
         REQUIRE(error);
         CHECK(error.getCode() == errc::FieldMissingValue);
      }

      SECTION("Field key not string")
      {
         Config config;
         std::string badFieldKeyJson = R"({
            "key": "root",
            "sections": [{
               "key": "workbench",
               "sections": [{
                  "key": "database",
                  "sections": [{
                     "key": "internalDatabase",
                     "fields": [{"key": 123, "value": "test"}]
                  }]
               }]
            }]
         })";
         Error error = config.parseFromJson(badFieldKeyJson);
         REQUIRE(error);
         CHECK(error.getCode() == errc::FieldKeyNotString);
      }

      SECTION("Field type mismatch errors")
      {
         Config config;

         // String field with non-string value
         std::string wrongStringJson = R"({
            "key": "root",
            "sections": [{
               "key": "workbench",
               "sections": [{
                  "key": "database",
                  "sections": [{
                     "key": "internalDatabase",
                     "fields": [{"key": "provider", "value": 123}]
                  }]
               }]
            }]
         })";
         Error error = config.parseFromJson(wrongStringJson);
         REQUIRE(error);
         CHECK(error.getCode() == errc::FieldMemberTypeMismatch);

         // Bool field with non-bool value
         std::string wrongBoolJson = R"({
            "key": "root",
            "sections": [{
               "key": "distributedWorkloads",
               "sections": [{
                  "key": "local",
                  "sections": [{
                     "key": "userGroupProfiles",
                     "sections": [{
                        "key": "testuser",
                        "fields": [{"key": "allow-custom-resources", "value": "true"}]
                     }]
                  }]
               }]
            }]
         })";
         error = config.parseFromJson(wrongBoolJson);
         REQUIRE(error);
         CHECK(error.getCode() == errc::FieldMemberTypeMismatch);

         // Float field with non-numeric value
         std::string wrongFloatJson = R"({
            "key": "root",
            "sections": [{
               "key": "distributedWorkloads",
               "sections": [{
                  "key": "kubernetes",
                  "sections": [{
                     "key": "userGroupProfiles",
                     "sections": [{
                        "key": "*",
                        "fields": [{"key": "default-cpus", "value": "not-a-number"}]
                     }]
                  }]
               }]
            }]
         })";
         error = config.parseFromJson(wrongFloatJson);
         REQUIRE(error);
         CHECK(error.getCode() == errc::FieldMemberTypeMismatch);

         // Array field with non-array value
         std::string wrongArrayJson = R"({
            "key": "root",
            "sections": [{
               "key": "distributedWorkloads",
               "sections": [{
                  "key": "kubernetes",
                  "sections": [{
                     "key": "userGroupProfiles",
                     "sections": [{
                        "key": "*",
                        "fields": [{"key": "container-images", "value": "not-an-array"}]
                     }]
                  }]
               }]
            }]
         })";
         error = config.parseFromJson(wrongArrayJson);
         REQUIRE(error);
         CHECK(error.getCode() == errc::FieldMemberTypeMismatch);
      }

      SECTION("Errors not array")
      {
         Config config;
         std::string badErrorsJson = R"({
            "key": "root",
            "errors": "not-an-array"
         })";
         Error error = config.parseFromJson(badErrorsJson);
         REQUIRE(error);
         CHECK(error.getCode() == errc::ErrorsNotArray);
      }
   }

   SECTION("Field Type Parsing")
   {
      SECTION("String fields")
      {
         Config config;
         std::string stringFieldJson = R"({
            "key": "root",
            "sections": [{
               "key": "workbench",
               "sections": [{
                  "key": "database",
                  "sections": [{
                     "key": "internalDatabase",
                     "fields": [
                        {"key": "provider", "value": "postgresql"},
                        {"key": "host", "value": "localhost"},
                        {"key": "username", "value": "testuser"}
                     ]
                  }]
               }]
            }]
         })";
         Error error = config.parseFromJson(stringFieldJson);
         REQUIRE(!error);
         CHECK(config.workbench.database.internalDatabase.provider == "postgresql");
         CHECK(config.workbench.database.internalDatabase.host == "localhost");
         CHECK(config.workbench.database.internalDatabase.username == "testuser");
      }

      SECTION("Boolean fields")
      {
         Config config;
         std::string boolFieldJson = R"({
            "key": "root",
            "sections": [{
               "key": "distributedWorkloads",
               "sections": [{
                  "key": "local",
                  "sections": [{
                     "key": "userGroupProfiles",
                     "sections": [{
                        "key": "testuser",
                        "fields": [
                           {"key": "allow-custom-resources", "value": true}
                        ]
                     }]
                  }]
               }]
            }]
         })";
         Error error = config.parseFromJson(boolFieldJson);
         REQUIRE(!error);
         REQUIRE(config.distributedWorkloads.local.userGroupProfiles.sections.size() == 1);
         CHECK(
             config.distributedWorkloads.local.userGroupProfiles.sections[0].allowCustomResources ==
             true);
      }

      SECTION("Float fields")
      {
         Config config;
         std::string floatFieldJson = R"({
            "key": "root",
            "sections": [{
               "key": "distributedWorkloads",
               "sections": [{
                  "key": "kubernetes",
                  "sections": [{
                     "key": "userGroupProfiles",
                     "sections": [{
                        "key": "*",
                        "fields": [
                           {"key": "default-cpus", "value": 2.5},
                           {"key": "default-mem-mb", "value": 4096.0},
                           {"key": "max-cpus", "value": 8}
                        ]
                     }]
                  }]
               }]
            }]
         })";
         Error error = config.parseFromJson(floatFieldJson);
         REQUIRE(!error);
         REQUIRE(config.distributedWorkloads.kubernetes.userGroupProfiles.sections.size() == 1);
         CHECK(config.distributedWorkloads.kubernetes.userGroupProfiles.sections[0].key == "*");
         CHECK(config.distributedWorkloads.kubernetes.userGroupProfiles.sections[0].defaultCpus ==
               2.5f);
         CHECK(config.distributedWorkloads.kubernetes.userGroupProfiles.sections[0].defaultMemMb ==
               4096.0f);
         CHECK(config.distributedWorkloads.kubernetes.userGroupProfiles.sections[0].maxCpus ==
               8.0f);
      }

      SECTION("String array fields")
      {
         Config config;
         std::string arrayFieldJson = R"({
            "key": "root",
            "sections": [{
               "key": "distributedWorkloads",
               "sections": [{
                  "key": "kubernetes", 
                  "sections": [{
                     "key": "userGroupProfiles",
                     "sections": [{
                        "key": "*",
                        "fields": [
                           {"key": "container-images", "value": ["image1:latest", "image2:v1.0"]},
                           {"key": "placement-constraints", "value": ["key1:value1", "key2"]}
                        ]
                     }]
                  }]
               }]
            }]
         })";
         Error error = config.parseFromJson(arrayFieldJson);
         REQUIRE(!error);
         REQUIRE(config.distributedWorkloads.kubernetes.userGroupProfiles.sections.size() == 1);
         CHECK(config.distributedWorkloads.kubernetes.userGroupProfiles.sections[0]
                   .containerImages.size() == 2);
         REQUIRE(config.distributedWorkloads.kubernetes.userGroupProfiles.sections[0]
                     .containerImages[0] == "image1:latest");
         REQUIRE(config.distributedWorkloads.kubernetes.userGroupProfiles.sections[0]
                     .containerImages[1] == "image2:v1.0");
         CHECK(config.distributedWorkloads.kubernetes.userGroupProfiles.sections[0]
                   .placementConstraints.size() == 2);
         REQUIRE(config.distributedWorkloads.kubernetes.userGroupProfiles.sections[0]
                     .placementConstraints[0] == "key1:value1");
         REQUIRE(config.distributedWorkloads.kubernetes.userGroupProfiles.sections[0]
                     .placementConstraints[1] == "key2");
      }
   }

   SECTION("Default Values")
   {
      SECTION("InternalDatabase field members have correct default values")
      {
         Config config;
         std::string emptyFieldsJson = R"({
            "key": "root",
            "sections": [{
               "key": "workbench",
               "sections": [{
                  "key": "database",
                  "sections": [{
                     "key": "internalDatabase",
                     "fields": []
                  }]
               }]
            }]
         })";

         Error error = config.parseFromJson(emptyFieldsJson);
         REQUIRE(!error);

         // Test that constructors initialize fields with correct defaults
         auto internalDb = config.workbench.database.internalDatabase;
         CHECK(internalDb.provider == "sqlite");
         CHECK(internalDb.directory == "/var/lib/rstudio-server");
         CHECK(internalDb.host == "localhost");
         CHECK(internalDb.port == 5432);
         CHECK(internalDb.username == "");
         CHECK(internalDb.password == "");
         CHECK(internalDb.connectionUri == "");
      }

      SECTION("AuditDatabase field members have correct default values")
      {
         Config config;
         std::string emptyFieldsJson = R"({
            "key": "root",
            "sections": [{
               "key": "workbench",
               "sections": [{
                  "key": "database",
                  "sections": [{
                     "key": "auditDatabase",
                     "fields": []
                  }]
               }]
            }]
         })";

         Error error = config.parseFromJson(emptyFieldsJson);
         REQUIRE(!error);

         // Test that constructors initialize fields with correct defaults
         auto auditDb = config.workbench.database.auditDatabase;
         CHECK(auditDb.provider == "");
         CHECK(auditDb.directory == "/var/lib/rstudio-server");
         CHECK(auditDb.host == "localhost");
         CHECK(auditDb.port == 5432);
         CHECK(auditDb.username == "");
         CHECK(auditDb.password == "");
         CHECK(auditDb.connectionUri == "");
      }

      SECTION("CustomOauth Section field members have correct default values")
      {
         Config config;
         std::string emptyFieldsJson = R"({
            "key": "root",
            "sections": [{
               "key": "workbench",
               "sections": [{
                  "key": "oauthIntegrations",
                  "sections": [{
                     "key": "customOauth",
                     "sections": [{
                        "key": "test-oauth",
                        "fields": []
                     }]
                  }]
               }]
            }]
         })";

         Error error = config.parseFromJson(emptyFieldsJson);
         REQUIRE(!error);

         // Test that constructors initialize fields with correct defaults
         REQUIRE(config.workbench.oauthIntegrations.customOauth.sections.size() == 1);
         auto customOauth = config.workbench.oauthIntegrations.customOauth.sections[0];
         CHECK(customOauth.name == "");
         CHECK(customOauth.clientId == "");
         CHECK(customOauth.clientSecret == "");
         CHECK(customOauth.tokenEndpointAuthMethod ==
               openid_auth::TokenEndpointAuthMethod::ClientSecretPost);
         CHECK(customOauth.authorizeUrl == "");
         CHECK(customOauth.tokenUrl == "");
         CHECK(customOauth.scopes.empty());
      }

      SECTION("SnowflakeIntegrations Section field members have correct default values")
      {
         Config config;
         std::string emptyFieldsJson = R"({
            "key": "root",
            "sections": [{
               "key": "workbench",
               "sections": [{
                  "key": "oauthIntegrations",
                  "sections": [{
                     "key": "snowflakeIntegrations",
                     "sections": [{
                        "key": "test-snowflake",
                        "fields": []
                     }]
                  }]
               }]
            }]
         })";

         Error error = config.parseFromJson(emptyFieldsJson);
         REQUIRE(!error);

         // Test that constructors initialize fields with correct defaults
         REQUIRE(config.workbench.oauthIntegrations.snowflakeIntegrations.sections.size() == 1);
         auto snowflake = config.workbench.oauthIntegrations.snowflakeIntegrations.sections[0];
         CHECK(snowflake.name == "");
         CHECK(snowflake.account == "");
         CHECK(snowflake.clientId == "");
         CHECK(snowflake.clientSecret == "");
      }

      SECTION("DatabricksIntegration Section field members have correct default values")
      {
         Config config;
         std::string emptyFieldsJson = R"({
            "key": "root",
            "sections": [{
               "key": "workbench",
               "sections": [{
                  "key": "oauthIntegrations",
                  "sections": [{
                     "key": "databricksIntegration",
                     "sections": [{
                        "key": "test-databricks",
                        "fields": []
                     }]
                  }]
               }]
            }]
         })";

         Error error = config.parseFromJson(emptyFieldsJson);
         REQUIRE(!error);

         // Test that constructors initialize fields with correct defaults
         REQUIRE(config.workbench.oauthIntegrations.databricksIntegration.sections.size() == 1);
         auto databricks = config.workbench.oauthIntegrations.databricksIntegration.sections[0];
         CHECK(databricks.name == "");
         CHECK(databricks.clientId == "");
         CHECK(databricks.clientSecret == "");
         CHECK(databricks.url == "");
      }

      SECTION("Kubernetes ResourceProfiles Section field members have correct default values")
      {
         Config config;
         std::string emptyFieldsJson = R"({
            "key": "root",
            "sections": [{
               "key": "distributedWorkloads",
               "sections": [{
                  "key": "kubernetes",
                  "sections": [{
                     "key": "resourceProfiles",
                     "sections": [{
                        "key": "test-resource-profile",
                        "fields": []
                     }]
                  }]
               }]
            }]
         })";

         Error error = config.parseFromJson(emptyFieldsJson);
         REQUIRE(!error);

         // Test that constructors initialize fields with correct defaults
         REQUIRE(config.distributedWorkloads.kubernetes.resourceProfiles.sections.size() == 1);
         auto resourceProfile = config.distributedWorkloads.kubernetes.resourceProfiles.sections[0];
         CHECK(resourceProfile.name == "");
         CHECK(resourceProfile.cpus == 0);
         CHECK(resourceProfile.cpusRequest == 0);
         CHECK(resourceProfile.memMb == 0);
         CHECK(resourceProfile.memMbRequest == 0);
         CHECK(resourceProfile.nvidiaGpus == 0);
         CHECK(resourceProfile.amdGpus == 0);
         CHECK(resourceProfile.placementConstraints.empty());
      }

      SECTION("Kubernetes UserGroupProfiles Section field members have correct default values")
      {
         Config config;
         std::string emptyFieldsJson = R"({
            "key": "root",
            "sections": [{
               "key": "distributedWorkloads",
               "sections": [{
                  "key": "kubernetes",
                  "sections": [{
                     "key": "userGroupProfiles",
                     "sections": [{
                        "key": "test-user-group-profile",
                        "fields": []
                     }]
                  }]
               }]
            }]
         })";

         Error error = config.parseFromJson(emptyFieldsJson);
         REQUIRE(!error);

         // Test that constructors initialize fields with correct defaults
         REQUIRE(config.distributedWorkloads.kubernetes.userGroupProfiles.sections.size() == 1);
         auto userGroupProfile =
             config.distributedWorkloads.kubernetes.userGroupProfiles.sections[0];
         CHECK(userGroupProfile.allowCustomResources == true);
         CHECK(userGroupProfile.defaultCpus == 0);
         CHECK(userGroupProfile.maxCpus == 0);
         CHECK(userGroupProfile.maxCpusRequest == 0);
         CHECK(userGroupProfile.cpuRequestRatio == 1.0f);
         CHECK(userGroupProfile.defaultMemMb == 0);
         CHECK(userGroupProfile.defaultMemMbRequest == 0);
         CHECK(userGroupProfile.maxMemMb == 0);
         CHECK(userGroupProfile.maxMemMbRequest == 0);
         CHECK(userGroupProfile.memoryRequestRatio == 1.0f);
         CHECK(userGroupProfile.defaultNvidiaGpus == 0);
         CHECK(userGroupProfile.maxNvidiaGpus == 0);
         CHECK(userGroupProfile.defaultAmdGpus == 0);
         CHECK(userGroupProfile.maxAmdGpus == 0);
         CHECK(userGroupProfile.containerImages.empty());
         CHECK(userGroupProfile.defaultContainerImage == "");
         CHECK(userGroupProfile.allowUnknownImages == true);
         CHECK(userGroupProfile.placementConstraints.empty());
         CHECK(userGroupProfile.jobJsonOverrides.empty());
         CHECK(userGroupProfile.resourceProfiles.empty());
      }

      SECTION("Slurm ResourceProfiles Section field members have correct default values")
      {
         Config config;
         std::string emptyFieldsJson = R"({
            "key": "root",
            "sections": [{
               "key": "distributedWorkloads",
               "sections": [{
                  "key": "slurm",
                  "sections": [{
                     "key": "resourceProfiles",
                     "sections": [{
                        "key": "test-slurm-resource-profile",
                        "fields": []
                     }]
                  }]
               }]
            }]
         })";

         Error error = config.parseFromJson(emptyFieldsJson);
         REQUIRE(!error);

         // Test that constructors initialize fields with correct defaults
         REQUIRE(config.distributedWorkloads.slurm.resourceProfiles.sections.size() == 1);
         auto resourceProfile = config.distributedWorkloads.slurm.resourceProfiles.sections[0];
         CHECK(resourceProfile.name == "");
         CHECK(resourceProfile.cpus == 0);
         CHECK(resourceProfile.memMb == 0);
         CHECK(resourceProfile.gpus == 0);
         CHECK(resourceProfile.partition == "");
      }

      SECTION("Slurm UserGroupProfiles Section field members have correct default values")
      {
         Config config;
         std::string emptyFieldsJson = R"({
            "key": "root",
            "sections": [{
               "key": "distributedWorkloads",
               "sections": [{
                  "key": "slurm",
                  "sections": [{
                     "key": "userGroupProfiles",
                     "sections": [{
                        "key": "test-slurm-user-group-profile",
                        "fields": []
                     }]
                  }]
               }]
            }]
         })";

         Error error = config.parseFromJson(emptyFieldsJson);
         REQUIRE(!error);

         // Test that constructors initialize fields with correct defaults
         REQUIRE(config.distributedWorkloads.slurm.userGroupProfiles.sections.size() == 1);
         auto userGroupProfile = config.distributedWorkloads.slurm.userGroupProfiles.sections[0];
         CHECK(userGroupProfile.allowCustomResources == true);
         CHECK(userGroupProfile.defaultCpus == 0);
         CHECK(userGroupProfile.defaultMemMb == 0);
         CHECK(userGroupProfile.maxCpus == 0);
         CHECK(userGroupProfile.maxMemMb == 0);
         CHECK(userGroupProfile.defaultGpus == 0);
         CHECK(userGroupProfile.maxGpus == 0);
         CHECK(userGroupProfile.allowedPartitions.empty());
         CHECK(userGroupProfile.defaultPartition == "");
         CHECK(userGroupProfile.resourceProfiles.empty());
         CHECK(userGroupProfile.singularityImageDirectory == "");
         CHECK(userGroupProfile.defaultSingularityImage == "default.simg");
      }

      SECTION("Local ResourceProfiles Section field members have correct default values")
      {
         Config config;
         std::string emptyFieldsJson = R"({
            "key": "root",
            "sections": [{
               "key": "distributedWorkloads",
               "sections": [{
                  "key": "local",
                  "sections": [{
                     "key": "resourceProfiles",
                     "sections": [{
                        "key": "test-local-resource-profile",
                        "fields": []
                     }]
                  }]
               }]
            }]
         })";

         Error error = config.parseFromJson(emptyFieldsJson);
         REQUIRE(!error);

         // Test that constructors initialize fields with correct defaults
         REQUIRE(config.distributedWorkloads.local.resourceProfiles.sections.size() == 1);
         auto resourceProfile = config.distributedWorkloads.local.resourceProfiles.sections[0];
         CHECK(resourceProfile.name == "");
         CHECK(resourceProfile.cpus == 0);
         CHECK(resourceProfile.memMb == 0);
      }

      SECTION("Local UserGroupProfiles Section field members have correct default values")
      {
         Config config;
         std::string emptyFieldsJson = R"({
            "key": "root",
            "sections": [{
               "key": "distributedWorkloads",
               "sections": [{
                  "key": "local",
                  "sections": [{
                     "key": "userGroupProfiles",
                     "sections": [{
                        "key": "test-local-user-group-profile",
                        "fields": []
                     }]
                  }]
               }]
            }]
         })";

         Error error = config.parseFromJson(emptyFieldsJson);
         REQUIRE(!error);

         // Test that constructors initialize fields with correct defaults
         REQUIRE(config.distributedWorkloads.local.userGroupProfiles.sections.size() == 1);
         auto userGroupProfile = config.distributedWorkloads.local.userGroupProfiles.sections[0];
         CHECK(userGroupProfile.allowCustomResources == false);
         CHECK(userGroupProfile.defaultCpus == 0);
         CHECK(userGroupProfile.defaultMemMb == 0);
         CHECK(userGroupProfile.maxCpus == 0);
         CHECK(userGroupProfile.maxMemMb == 0);
         CHECK(userGroupProfile.resourceProfiles.empty());
      }
   }

   SECTION("Section Key Assignment")
   {
      SECTION("Keys are correctly assigned to sections")
      {
         Config config;
         std::string keyTestJson = R"({
            "key": "root",
            "sections": [{
               "key": "distributedWorkloads",
               "sections": [{
                  "key": "kubernetes",
                  "sections": [{
                     "key": "userGroupProfiles",
                     "sections": [{
                        "key": "global-profile"
                     }]
                  }, {
                     "key": "resourceProfiles",
                     "sections": [{
                        "key": "small-profile"
                     }, {
                        "key": "large-profile"
                     }]
                  }]
               }]
            }, {
               "key": "workbench",
               "sections": [{
                  "key": "oauthIntegrations",
                  "sections": [{
                     "key": "snowflakeIntegrations",
                     "sections": [{
                        "key": "snowflake-account-1"
                     }]
                  }]
               }]
            }]
         })";

         Error error = config.parseFromJson(keyTestJson);
         REQUIRE(!error);

         // Verify keys are set correctly
         CHECK(config.key == "root");
         CHECK(config.distributedWorkloads.key == "distributedWorkloads");
         CHECK(config.distributedWorkloads.kubernetes.key == "kubernetes");
         CHECK(config.distributedWorkloads.kubernetes.userGroupProfiles.key == "userGroupProfiles");
         CHECK(config.distributedWorkloads.kubernetes.resourceProfiles.key == "resourceProfiles");
         CHECK(config.workbench.key == "workbench");
         CHECK(config.workbench.oauthIntegrations.key == "oauthIntegrations");
         CHECK(config.workbench.oauthIntegrations.snowflakeIntegrations.key ==
               "snowflakeIntegrations");

         // Verify multi-valued section keys
         REQUIRE(config.distributedWorkloads.kubernetes.userGroupProfiles.sections.size() == 1);
         CHECK(config.distributedWorkloads.kubernetes.userGroupProfiles.sections[0].key ==
               "global-profile");
         REQUIRE(config.distributedWorkloads.kubernetes.resourceProfiles.sections.size() == 2);
         CHECK(config.distributedWorkloads.kubernetes.resourceProfiles.sections[0].key ==
               "small-profile");
         CHECK(config.distributedWorkloads.kubernetes.resourceProfiles.sections[1].key ==
               "large-profile");
         REQUIRE(config.workbench.oauthIntegrations.snowflakeIntegrations.sections.size() == 1);
         CHECK(config.workbench.oauthIntegrations.snowflakeIntegrations.sections[0].key ==
               "snowflake-account-1");
      }
   }

   SECTION("Multi-valued Sections")
   {
      SECTION("Multiple sections of same type")
      {
         Config config;
         std::string multiSectionJson = R"({
            "key": "root",
            "sections": [{
               "key": "distributedWorkloads",
               "sections": [{
                  "key": "slurm",
                  "sections": [{
                     "key": "userGroupProfiles",
                     "sections": [
                        {
                           "key": "*",
                           "fields": [
                              {"key": "default-cpus", "value": 2.0},
                              {"key": "max-mem-mb", "value": 8192.0},
                              {"key": "allowed-partitions", "value": ["general", "gpu"]}
                           ]
                        },
                        {
                           "key": "@developers",
                           "fields": [
                              {"key": "default-cpus", "value": 4.0},
                              {"key": "max-cpus", "value": 16.0}
                           ]
                        },
                        {
                           "key": "john.doe",
                           "fields": [
                              {"key": "max-cpus", "value": 32.0},
                              {"key": "default-singularity-image", "value": "custom.sif"}
                           ]
                        }
                     ]
                  }, {
                     "key": "resourceProfiles",
                     "sections": [
                        {
                           "key": "small",
                           "fields": [
                              {"key": "cpus", "value": 1.0},
                              {"key": "mem-mb", "value": 1024.0}
                           ]
                        },
                        {
                           "key": "medium",
                           "fields": [
                              {"key": "cpus", "value": 4.0},
                              {"key": "mem-mb", "value": 8192.0},
                              {"key": "partition", "value": "general"}
                           ]
                        }
                     ]
                  }]
               }]
            }]
         })";

         Error error = config.parseFromJson(multiSectionJson);
         REQUIRE(!error);

         // Verify multiple user/group profiles
         auto& userProfiles = config.distributedWorkloads.slurm.userGroupProfiles.sections;
         CHECK(userProfiles.size() == 3);

         CHECK(userProfiles[0].key == "*");
         CHECK(userProfiles[0].defaultCpus == 2.0f);
         CHECK(userProfiles[0].maxMemMb == 8192.0f);
         CHECK(userProfiles[0].allowedPartitions.size() == 2);
         REQUIRE(userProfiles[0].allowedPartitions[0] == "general");
         REQUIRE(userProfiles[0].allowedPartitions[1] == "gpu");

         CHECK(userProfiles[1].key == "@developers");
         CHECK(userProfiles[1].defaultCpus == 4.0f);
         CHECK(userProfiles[1].maxCpus == 16.0f);

         CHECK(userProfiles[2].key == "john.doe");
         CHECK(userProfiles[2].maxCpus == 32.0f);
         CHECK(userProfiles[2].defaultSingularityImage == "custom.sif");

         // Verify multiple resource profiles
         auto& resourceProfiles = config.distributedWorkloads.slurm.resourceProfiles.sections;
         CHECK(resourceProfiles.size() == 2);

         CHECK(resourceProfiles[0].key == "small");
         CHECK(resourceProfiles[0].cpus == 1.0f);
         CHECK(resourceProfiles[0].memMb == 1024.0f);

         CHECK(resourceProfiles[1].key == "medium");
         CHECK(resourceProfiles[1].cpus == 4.0f);
         CHECK(resourceProfiles[1].memMb == 8192.0f);
         CHECK(resourceProfiles[1].partition == "general");
      }
   }

   SECTION("Validation Errors")
   {
      SECTION("Section-level validation errors")
      {
         Config config;
         std::string sectionErrorsJson = R"({
            "key": "root",
            "sections": [{
               "key": "workbench",
               "sections": [{
                  "key": "database",
                  "sections": [{
                     "key": "internalDatabase",
                     "errors": [
                        {
                           "level": "error",
                           "type": "constraint",
                           "message": "This is a constraint error"
                        },
                        {
                           "level": "warning", 
                           "type": "unrecognized_key",
                           "message": "This is a unrecognized key error"
                        }
                     ]
                  }]
               }]
            }]
         })";

         Error error = config.parseFromJson(sectionErrorsJson);
         REQUIRE(!error);

         auto& internalDb = config.workbench.database.internalDatabase;

         REQUIRE(internalDb.hasValidationErrors());
         CHECK(internalDb.validationErrors.size() == 2);

         // Check first validation error (constraint error)
         CHECK(internalDb.validationErrors[0].level == validation::ValidationErrorLevel::Error);
         CHECK(internalDb.validationErrors[0].error.getCode() == validation::errc::Constraint);
         CHECK(internalDb.validationErrors[0].error.getProperty("message") ==
               "This is a constraint error");

         // Check second validation error (unrecognized key warning)
         CHECK(internalDb.validationErrors[1].level == validation::ValidationErrorLevel::Warning);
         CHECK(internalDb.validationErrors[1].error.getCode() == validation::errc::UnrecognizedKey);
         CHECK(internalDb.validationErrors[1].error.getProperty("message") ==
               "This is a unrecognized key error");
      }

      SECTION("Section-level errors only apply to their section")
      {
         Config config;
         std::string sectionErrorsJson = R"({
            "key": "root",
            "sections": [{
               "key": "workbench",
               "sections": [{
                  "key": "database",
                  "sections": [{
                     "key": "internalDatabase",
                     "errors": [
                        {
                           "level": "error",
                           "type": "constraint",
                           "message": "This is a constraint error"
                        }
                     ]}, {
                     "key": "auditDatabase",
                     "errors": [
                        {
                           "level": "warning", 
                           "type": "unrecognized_key",
                           "message": "This is a unrecognized key error"
                        }
                     ]
                  }]
               }]
            }]
         })";

         Error error = config.parseFromJson(sectionErrorsJson);
         REQUIRE(!error);

         auto& internalDb = config.workbench.database.internalDatabase;

         REQUIRE(internalDb.hasValidationErrors());
         CHECK(internalDb.validationErrors.size() == 1);

         // Check internalDb validation error (constraint error)
         CHECK(internalDb.validationErrors[0].level == validation::ValidationErrorLevel::Error);
         CHECK(internalDb.validationErrors[0].error.getCode() == validation::errc::Constraint);
         CHECK(internalDb.validationErrors[0].error.getProperty("message") ==
               "This is a constraint error");

         auto& auditDb = config.workbench.database.auditDatabase;

         REQUIRE(auditDb.hasValidationErrors());
         CHECK(auditDb.validationErrors.size() == 1);

         // Check auditDb validation error (unrecognized key warning)
         CHECK(auditDb.validationErrors[0].level == validation::ValidationErrorLevel::Warning);
         CHECK(auditDb.validationErrors[0].error.getCode() == validation::errc::UnrecognizedKey);
         CHECK(auditDb.validationErrors[0].error.getProperty("message") ==
               "This is a unrecognized key error");
      }

      SECTION("Field-level validation errors")
      {
         Config config;
         std::string fieldErrorsJson = R"({
            "key": "root",
            "sections": [{
               "key": "distributedWorkloads",
               "sections": [{
                  "key": "kubernetes",
                  "sections": [{
                     "key": "userGroupProfiles",
                     "sections": [{
                        "key": "*",
                        "fields": [
                           {
                              "key": "default-cpus",
                              "value": 2.0,
                              "errors": [
                                 {
                                    "level": "warning",
                                    "type": "constraint",
                                    "message": "CPU value exceeds recommended limits"
                                 }
                              ]
                           },
                           {
                              "key": "max-mem-mb",
                              "value": 16384.0,
                              "errors": [
                                 {
                                    "level": "error",
                                    "type": "constraint", 
                                    "message": "Memory limit too high for cluster"
                                 }
                              ]
                           }
                        ]
                     }]
                  }]
               }]
            }]
         })";

         Error error = config.parseFromJson(fieldErrorsJson);
         REQUIRE(!error);

         auto& kubeProfile = config.distributedWorkloads.kubernetes.userGroupProfiles.sections[0];
         REQUIRE(kubeProfile.hasValidationErrors());
         CHECK(kubeProfile.validationErrors.size() == 2);
         CHECK(kubeProfile.validationErrors[0].error.getCode() == validation::errc::Constraint);
         CHECK(kubeProfile.validationErrors[1].error.getCode() == validation::errc::Constraint);
         CHECK(kubeProfile.defaultCpus == 2.0f);
         CHECK(kubeProfile.maxMemMb == 16384.0f);
      }

      SECTION("Root-level validation errors")
      {
         Config config;
         std::string rootErrorsJson = R"({
            "key": "root",
            "errors": [
               {
                  "level": "info",
                  "type": "version_mismatch",
                  "message": "Configuration version is outdated"
               }
            ],
            "sections": []
         })";

         Error error = config.parseFromJson(rootErrorsJson);
         REQUIRE(!error);

         REQUIRE(config.hasValidationErrors());
         CHECK(config.validationErrors.size() == 1);
         CHECK(config.validationErrors[0].error.getCode() == validation::errc::VersionMismatch);
      }
   }

   SECTION("hasCriticalValidationErrors Function")
   {
      SECTION("No validation errors returns false")
      {
         Config config;
         std::string noErrorsJson = R"({
            "key": "root",
            "sections": [{
               "key": "workbench",
               "sections": [{
                  "key": "database",
                  "sections": [{
                     "key": "internalDatabase",
                     "fields": [{"key": "provider", "value": "sqlite"}]
                  }]
               }]
            }]
         })";

         Error error = config.parseFromJson(noErrorsJson);
         REQUIRE(!error);

         CHECK(!config.hasCriticalValidationErrors());
         CHECK(!config.workbench.hasCriticalValidationErrors());
         CHECK(!config.workbench.database.hasCriticalValidationErrors());
         CHECK(!config.workbench.database.internalDatabase.hasCriticalValidationErrors());
      }

      SECTION("Only warnings and info return false")
      {
         Config config;
         std::string warningOnlyJson = R"({
            "key": "root",
            "errors": [
               {
                  "level": "warning",
                  "type": "constraint",
                  "message": "This is a warning message"
               },
               {
                  "level": "info",
                  "type": "version_mismatch",
                  "message": "This is an info message"
               }
            ],
            "sections": [{
               "key": "workbench",
               "sections": [{
                  "key": "database",
                  "sections": [{
                     "key": "internalDatabase",
                     "errors": [
                        {
                           "level": "warning",
                           "type": "unrecognized_key",
                           "message": "This is another warning"
                        }
                     ],
                     "fields": [{"key": "provider", "value": "sqlite"}]
                  }]
               }]
            }]
         })";

         Error error = config.parseFromJson(warningOnlyJson);
         REQUIRE(!error);

         CHECK(!config.hasCriticalValidationErrors());
         CHECK(!config.workbench.database.internalDatabase.hasCriticalValidationErrors());

         // Verify warnings/info are still present
         CHECK(config.hasValidationErrors());
         CHECK(config.workbench.database.internalDatabase.hasValidationErrors());
      }

      SECTION("Only error level returns true")
      {
         Config config;
         std::string errorOnlyJson = R"({
            "key": "root",
            "sections": [{
               "key": "workbench",
               "sections": [{
                  "key": "database",
                  "sections": [{
                     "key": "internalDatabase",
                     "errors": [
                        {
                           "level": "error",
                           "type": "constraint",
                           "message": "This is a critical error"
                        }
                     ],
                     "fields": [{"key": "provider", "value": "sqlite"}]
                  }]
               }]
            }]
         })";

         Error error = config.parseFromJson(errorOnlyJson);
         REQUIRE(!error);

         CHECK(config.workbench.database.internalDatabase.hasCriticalValidationErrors());
         CHECK(config.workbench.database.internalDatabase.hasValidationErrors());
      }

      SECTION("Mixed error levels - errors present returns true")
      {
         Config config;
         std::string mixedErrorsJson = R"({
            "key": "root",
            "errors": [
               {
                  "level": "info",
                  "type": "version_mismatch",
                  "message": "Configuration version is outdated"
               }
            ],
            "sections": [{
               "key": "distributedWorkloads",
               "sections": [{
                  "key": "kubernetes",
                  "sections": [{
                     "key": "userGroupProfiles",
                     "sections": [{
                        "key": "*",
                        "fields": [
                           {
                              "key": "default-cpus",
                              "value": 2.0,
                              "errors": [
                                 {
                                    "level": "warning",
                                    "type": "constraint",
                                    "message": "CPU value exceeds recommended limits"
                                 },
                                 {
                                    "level": "error",
                                    "type": "constraint",
                                    "message": "CPU value is invalid"
                                 }
                              ]
                           },
                           {
                              "key": "max-mem-mb",
                              "value": 16384.0,
                              "errors": [
                                 {
                                    "level": "info",
                                    "type": "constraint",
                                    "message": "Memory setting is noted"
                                 }
                              ]
                           }
                        ]
                     }]
                  }]
               }]
            }]
         })";

         Error error = config.parseFromJson(mixedErrorsJson);
         REQUIRE(!error);

         // Root level only has info, so should be false
         CHECK(!config.hasCriticalValidationErrors());

         // Kubernetes profile has errors mixed with warnings, so should be true
         auto& kubeProfile = config.distributedWorkloads.kubernetes.userGroupProfiles.sections[0];
         CHECK(kubeProfile.hasCriticalValidationErrors());
         CHECK(kubeProfile.hasValidationErrors());

         // Verify the specific errors are there
         REQUIRE(kubeProfile.validationErrors.size() == 3);
         CHECK(kubeProfile.validationErrors[0].level == validation::ValidationErrorLevel::Warning);
         CHECK(kubeProfile.validationErrors[1].level == validation::ValidationErrorLevel::Error);
         CHECK(kubeProfile.validationErrors[2].level == validation::ValidationErrorLevel::Info);
      }

      SECTION("Different section types with critical errors")
      {
         Config config;
         std::string multipleSectionsJson = R"({
            "key": "root",
            "sections": [
               {
                  "key": "workbench",
                  "sections": [{
                     "key": "oauthIntegrations",
                     "sections": [{
                        "key": "snowflakeIntegrations",
                        "sections": [{
                           "key": "prod-snowflake",
                           "errors": [
                              {
                                 "level": "error",
                                 "type": "constraint",
                                 "message": "Invalid Snowflake configuration"
                              }
                           ],
                           "fields": [{"key": "account", "value": "test.account"}]
                        }]
                     }]
                  }]
               },
               {
                  "key": "distributedWorkloads",
                  "sections": [{
                     "key": "slurm",
                     "sections": [{
                        "key": "resourceProfiles",
                        "sections": [{
                           "key": "test-profile",
                           "errors": [
                              {
                                 "level": "warning",
                                 "type": "unrecognized_key",
                                 "message": "Unknown resource setting"
                              }
                           ],
                           "fields": [{"key": "cpus", "value": 4.0}]
                        }]
                     }]
                  }]
               }
            ]
         })";

         Error error = config.parseFromJson(multipleSectionsJson);
         REQUIRE(!error);

         // Snowflake integration has error level
         auto& snowflakeSection =
             config.workbench.oauthIntegrations.snowflakeIntegrations.sections[0];
         CHECK(snowflakeSection.hasCriticalValidationErrors());
         CHECK(snowflakeSection.hasValidationErrors());

         // Slurm resource profile has only warning level
         auto& slurmProfile = config.distributedWorkloads.slurm.resourceProfiles.sections[0];
         CHECK(!slurmProfile.hasCriticalValidationErrors());
         CHECK(slurmProfile.hasValidationErrors());
      }

      SECTION("Hierarchical error propagation behavior")
      {
         Config config;
         std::string hierarchicalJson = R"({
            "key": "root",
            "sections": [{
               "key": "distributedWorkloads",
               "errors": [
                  {
                     "level": "warning",
                     "type": "constraint",
                     "message": "Distributed workloads configuration warning"
                  }
               ],
               "sections": [{
                  "key": "local",
                  "sections": [{
                     "key": "userGroupProfiles",
                     "sections": [{
                        "key": "test-user",
                        "errors": [
                           {
                              "level": "error",
                              "type": "constraint",
                              "message": "User profile has critical error"
                           }
                        ],
                        "fields": [{"key": "max-cpus", "value": 8.0}]
                     }]
                  }]
               }]
            }]
         })";

         Error error = config.parseFromJson(hierarchicalJson);
         REQUIRE(!error);

         // Parent section (distributedWorkloads) only has warning
         CHECK(!config.distributedWorkloads.hasCriticalValidationErrors());
         CHECK(config.distributedWorkloads.hasValidationErrors());

         // Child section (local user profile) has error
         auto& localProfile = config.distributedWorkloads.local.userGroupProfiles.sections[0];
         CHECK(localProfile.hasCriticalValidationErrors());
         CHECK(localProfile.hasValidationErrors());
      }

      SECTION("Empty errors array returns false")
      {
         Config config;
         std::string emptyErrorsJson = R"({
            "key": "root",
            "errors": [],
            "sections": [{
               "key": "workbench",
               "sections": [{
                  "key": "database",
                  "sections": [{
                     "key": "internalDatabase",
                     "errors": [],
                     "fields": [{"key": "provider", "value": "sqlite"}]
                  }]
               }]
            }]
         })";

         Error error = config.parseFromJson(emptyErrorsJson);
         REQUIRE(!error);

         CHECK(!config.hasCriticalValidationErrors());
         CHECK(!config.hasValidationErrors());
         CHECK(!config.workbench.database.internalDatabase.hasCriticalValidationErrors());
         CHECK(!config.workbench.database.internalDatabase.hasValidationErrors());
      }
   }

   SECTION("OAuth Token Endpoint Auth Method Field")
   {
      SECTION("client-secret-post mode")
      {
         Config config;
         std::string postModeJson = R"({
            "key": "root",
            "sections": [{
               "key": "workbench",
               "sections": [{
                  "key": "oauthIntegrations",
                  "sections": [{
                     "key": "customOauth",
                     "sections": [{
                        "key": "test-oauth-post",
                        "fields": [
                           {"key": "client-id", "value": "test-client-id"},
                           {"key": "token-endpoint-auth-method", "value": "client-secret-post"},
                           {"key": "authorize-url", "value": "https://provider.com/authorize"},
                           {"key": "token-url", "value": "https://provider.com/token"}
                        ]
                     }]
                  }]
               }]
            }]
         })";

         Error error = config.parseFromJson(postModeJson);
         REQUIRE(!error);

         REQUIRE(config.workbench.oauthIntegrations.customOauth.sections.size() == 1);
         auto customOauth = config.workbench.oauthIntegrations.customOauth.sections[0];
         CHECK(customOauth.tokenEndpointAuthMethod ==
               openid_auth::TokenEndpointAuthMethod::ClientSecretPost);
      }

      SECTION("client-secret-basic mode")
      {
         Config config;
         std::string basicModeJson = R"({
            "key": "root",
            "sections": [{
               "key": "workbench",
               "sections": [{
                  "key": "oauthIntegrations",
                  "sections": [{
                     "key": "customOauth",
                     "sections": [{
                        "key": "test-oauth-basic",
                        "fields": [
                           {"key": "client-id", "value": "test-client-id"},
                           {"key": "token-endpoint-auth-method", "value": "client-secret-basic"},
                           {"key": "authorize-url", "value": "https://provider.com/authorize"},
                           {"key": "token-url", "value": "https://provider.com/token"}
                        ]
                     }]
                  }]
               }]
            }]
         })";

         Error error = config.parseFromJson(basicModeJson);
         REQUIRE(!error);

         REQUIRE(config.workbench.oauthIntegrations.customOauth.sections.size() == 1);
         auto customOauth = config.workbench.oauthIntegrations.customOauth.sections[0];
         CHECK(customOauth.tokenEndpointAuthMethod ==
               openid_auth::TokenEndpointAuthMethod::ClientSecretBasic);
      }

      SECTION("defaults to client-secret-post when not specified")
      {
         Config config;
         std::string defaultModeJson = R"({
            "key": "root",
            "sections": [{
               "key": "workbench",
               "sections": [{
                  "key": "oauthIntegrations",
                  "sections": [{
                     "key": "customOauth",
                     "sections": [{
                        "key": "test-oauth-default",
                        "fields": [
                           {"key": "client-id", "value": "test-client-id"},
                           {"key": "authorize-url", "value": "https://provider.com/authorize"},
                           {"key": "token-url", "value": "https://provider.com/token"}
                        ]
                     }]
                  }]
               }]
            }]
         })";

         Error error = config.parseFromJson(defaultModeJson);
         REQUIRE(!error);

         REQUIRE(config.workbench.oauthIntegrations.customOauth.sections.size() == 1);
         auto customOauth = config.workbench.oauthIntegrations.customOauth.sections[0];
         CHECK(customOauth.tokenEndpointAuthMethod ==
               openid_auth::TokenEndpointAuthMethod::ClientSecretPost);
      }
   }

   SECTION("OAuth Integrations Multi-valued Sections")
   {
      SECTION("Multiple OAuth integration sections")
      {
         Config config;
         std::string oauthJson = R"({
            "key": "root",
            "sections": [{
               "key": "workbench",
               "sections": [{
                  "key": "oauthIntegrations",
                  "sections": [
                     {
                        "key": "snowflakeIntegrations",
                        "sections": [
                           {
                              "key": "prod-account",
                              "fields": [
                                 {"key": "name", "value": "Production Snowflake"},
                                 {"key": "account", "value": "abc123.us-east-1"},
                                 {"key": "client-id", "value": "prod-client-id"},
                                 {"key": "client-secret", "value": "prod-secret"}
                              ]
                           },
                           {
                              "key": "dev-account", 
                              "fields": [
                                 {"key": "account", "value": "def456.us-west-2"},
                                 {"key": "client-id", "value": "dev-client-id"},
                                 {"key": "client-secret", "value": "dev-secret"}
                              ]
                           }
                        ]
                     },
                     {
                        "key": "databricksIntegration",
                        "sections": [
                           {
                              "key": "main-workspace",
                              "fields": [
                                 {"key": "name", "value": "Main Databricks Workspace"},
                                 {"key": "url", "value": "https://dbc-12345678-9abc.cloud.databricks.com"},
                                 {"key": "client-id", "value": "databricks-client"},
                                 {"key": "client-secret", "value": "databricks-secret"}
                              ]
                           }
                        ]
                     },
                     {
                        "key": "customOauth",
                        "sections": [
                           {
                              "key": "github-oauth",
                              "fields": [
                                 {"key": "name", "value": "GitHub Integration"},
                                 {"key": "client-id", "value": "github-app-id"},
                                 {"key": "client-secret", "value": "github-secret"},
                                 {"key": "authorize-url", "value": "https://github.com/login/oauth/authorize"},
                                 {"key": "token-url", "value": "https://github.com/login/oauth/access_token"},
                                 {"key": "scopes", "value": ["repo", "user"]}
                              ]
                           }
                        ]
                     }
                  ]
               }]
            }]
         })";

         Error error = config.parseFromJson(oauthJson);
         REQUIRE(!error);

         // Verify Snowflake integrations
         auto& snowflakeIntegrations =
             config.workbench.oauthIntegrations.snowflakeIntegrations.sections;
         CHECK(snowflakeIntegrations.size() == 2);

         CHECK(snowflakeIntegrations[0].key == "prod-account");
         CHECK(snowflakeIntegrations[0].name == "Production Snowflake");
         CHECK(snowflakeIntegrations[0].account == "abc123.us-east-1");
         CHECK(snowflakeIntegrations[0].clientId == "prod-client-id");
         CHECK(snowflakeIntegrations[0].clientSecret == "prod-secret"); // pragma: allowlist secret

         CHECK(snowflakeIntegrations[1].key == "dev-account");
         CHECK(snowflakeIntegrations[1].account == "def456.us-west-2");
         CHECK(snowflakeIntegrations[1].clientId == "dev-client-id");

         // Verify Databricks integration
         auto& databricksIntegrations =
             config.workbench.oauthIntegrations.databricksIntegration.sections;
         CHECK(databricksIntegrations.size() == 1);
         CHECK(databricksIntegrations[0].key == "main-workspace");
         CHECK(databricksIntegrations[0].name == "Main Databricks Workspace");
         CHECK(databricksIntegrations[0].url == "https://dbc-12345678-9abc.cloud.databricks.com");

         // Verify Custom OAuth
         auto& customOauth = config.workbench.oauthIntegrations.customOauth.sections;
         CHECK(customOauth.size() == 1);
         CHECK(customOauth[0].key == "github-oauth");
         CHECK(customOauth[0].name == "GitHub Integration");
         CHECK(customOauth[0].tokenEndpointAuthMethod ==
               openid_auth::TokenEndpointAuthMethod::ClientSecretPost);
         CHECK(customOauth[0].authorizeUrl == "https://github.com/login/oauth/authorize");
         CHECK(customOauth[0].tokenUrl == "https://github.com/login/oauth/access_token");
         CHECK(customOauth[0].scopes.size() == 2);
         REQUIRE(customOauth[0].scopes[0] == "repo");
         REQUIRE(customOauth[0].scopes[1] == "user");
      }
   }

   SECTION("Complex Nested Configuration")
   {
      SECTION("Full realistic configuration")
      {
         Config config;
         std::string fullConfigJson = R"({
            "key": "root",
            "sections": [
               {
                  "key": "distributedWorkloads",
                  "sections": [
                     {
                        "key": "kubernetes",
                        "sections": [
                           {
                              "key": "userGroupProfiles",
                              "sections": [
                                 {
                                    "key": "*",
                                    "fields": [
                                       {"key": "default-cpus", "value": 1.0},
                                       {"key": "default-mem-mb", "value": 2048.0},
                                       {"key": "container-images", "value": ["rstudio/workbench:latest"]},
                                       {"key": "allow-unknown-images", "value": false}
                                    ]
                                 }
                              ]
                           },
                           {
                              "key": "resourceProfiles", 
                              "sections": [
                                 {
                                    "key": "small",
                                    "fields": [
                                       {"key": "cpus", "value": 1.0},
                                       {"key": "mem-mb", "value": 1024.0}
                                    ]
                                 },
                                 {
                                    "key": "large",
                                    "fields": [
                                       {"key": "cpus", "value": 8.0},
                                       {"key": "mem-mb", "value": 16384.0},
                                       {"key": "nvidia-gpus", "value": 1.0}
                                    ]
                                 }
                              ]
                           }
                        ]
                     }
                  ]
               },
               {
                  "key": "workbench",
                  "sections": [
                     {
                        "key": "database",
                        "sections": [
                           {
                              "key": "internalDatabase",
                              "fields": [
                                 {"key": "provider", "value": "postgresql"},
                                 {"key": "host", "value": "db.company.com"},
                                 {"key": "port", "value": 5432.0},
                                 {"key": "username", "value": "workbench_user"}
                              ]
                           }
                        ]
                     }
                  ]
               }
            ]
         })";

         Error error = config.parseFromJson(fullConfigJson);
         REQUIRE(!error);

         // Verify complex nested structure parsing
         CHECK(config.key == "root");
         REQUIRE(config.distributedWorkloads.kubernetes.userGroupProfiles.sections.size() == 1);
         REQUIRE(config.distributedWorkloads.kubernetes.resourceProfiles.sections.size() == 2);
         CHECK(config.workbench.database.internalDatabase.provider == "postgresql");
         CHECK(config.workbench.database.internalDatabase.host == "db.company.com");
         CHECK(config.workbench.database.internalDatabase.port == 5432.0f);

         // Verify resource profiles
         auto& resourceProfiles = config.distributedWorkloads.kubernetes.resourceProfiles.sections;
         CHECK(resourceProfiles[0].key == "small");
         CHECK(resourceProfiles[0].cpus == 1.0f);
         CHECK(resourceProfiles[0].memMb == 1024.0f);
         CHECK(resourceProfiles[1].key == "large");
         CHECK(resourceProfiles[1].cpus == 8.0f);
         CHECK(resourceProfiles[1].memMb == 16384.0f);
         CHECK(resourceProfiles[1].nvidiaGpus == 1.0f);
      }
   }
}

} // namespace tests
} // namespace admin_ui
} // namespace server
} // namespace rstudio
