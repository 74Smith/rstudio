/*
 * ConfigTypesTests.cpp
 *
 * Copyright (C) 2025 by Posit Software, PBC
 *
 * This file tests the auto-generated ConfigTypes classes.
 */

#include "ConfigTypes.gen.hpp"
#include "ConfigTypesErrors.hpp"
#include <gtest/gtest.h>

#include <shared_core/json/Json.hpp>

using namespace rstudio::core;
using namespace rstudio::core::json;
using namespace rstudio::server::admin_ui;
using namespace rstudio::server::admin_ui::config;

namespace rstudio {
namespace server {
namespace admin_ui {
namespace tests {

// JSON Parsing Errors Tests

TEST(ConfigTypesTests, InvalidJsonSyntax)
{
   Config config;
   std::string invalidJson = "{ invalid json }";
   Error error = config.parseFromJson(invalidJson);
   ASSERT_TRUE(error);
}

TEST(ConfigTypesTests, NonObjectRootJson)
{
   Config config;
   std::string arrayJson = "[]";
   Error error = config.parseFromJson(arrayJson);
   ASSERT_TRUE(error);
   EXPECT_EQ(error.getCode(), errc::JsonNotObject);
}

TEST(ConfigTypesTests, SectionsNotArray)
{
   Config config;
   std::string badSectionsJson = R"({"key": "root", "sections": "not-an-array"})";
   Error error = config.parseFromJson(badSectionsJson);
   ASSERT_TRUE(error);
   EXPECT_EQ(error.getCode(), errc::SectionsNotArray);
}

TEST(ConfigTypesTests, SectionNotObject)
{
   Config config;
   std::string badSectionJson = R"({"key": "root", "sections": ["not-an-object"]})";
   Error error = config.parseFromJson(badSectionJson);
   ASSERT_TRUE(error);
   EXPECT_EQ(error.getCode(), errc::SectionNotObject);
}

TEST(ConfigTypesTests, SectionMissingKey)
{
   Config config;
   std::string noKeyJson = R"({"key":"root","sections": [{}]})";
   Error error = config.parseFromJson(noKeyJson);
   ASSERT_TRUE(error);
   EXPECT_EQ(error.getCode(), errc::SectionMissingKey);
}

TEST(ConfigTypesTests, SectionKeyNotString)
{
   Config config;
   std::string badKeyJson = R"({"key": "root", "sections": [{"key": 123}]})";
   Error error = config.parseFromJson(badKeyJson);
   ASSERT_TRUE(error);
   EXPECT_EQ(error.getCode(), errc::SectionKeyNotString);
}

TEST(ConfigTypesTests, FieldsNotArray)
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
   ASSERT_TRUE(error);
   EXPECT_EQ(error.getCode(), errc::FieldsNotArray);
}

TEST(ConfigTypesTests, FieldNotObject)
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
   ASSERT_TRUE(error);
   EXPECT_EQ(error.getCode(), errc::FieldNotObject);
}

TEST(ConfigTypesTests, FieldMissingKey)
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
   ASSERT_TRUE(error);
   EXPECT_EQ(error.getCode(), errc::FieldMissingKey);
}

TEST(ConfigTypesTests, FieldMissingValue)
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
   ASSERT_TRUE(error);
   EXPECT_EQ(error.getCode(), errc::FieldMissingValue);
}

TEST(ConfigTypesTests, FieldKeyNotString)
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
   ASSERT_TRUE(error);
   EXPECT_EQ(error.getCode(), errc::FieldKeyNotString);
}

TEST(ConfigTypesTests, FieldTypeMismatch_StringField)
{
   Config config;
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
   ASSERT_TRUE(error);
   EXPECT_EQ(error.getCode(), errc::FieldMemberTypeMismatch);
}

TEST(ConfigTypesTests, FieldTypeMismatch_BoolField)
{
   Config config;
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
   Error error = config.parseFromJson(wrongBoolJson);
   ASSERT_TRUE(error);
   EXPECT_EQ(error.getCode(), errc::FieldMemberTypeMismatch);
}

TEST(ConfigTypesTests, FieldTypeMismatch_FloatField)
{
   Config config;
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
   Error error = config.parseFromJson(wrongFloatJson);
   ASSERT_TRUE(error);
   EXPECT_EQ(error.getCode(), errc::FieldMemberTypeMismatch);
}

TEST(ConfigTypesTests, FieldTypeMismatch_ArrayField)
{
   Config config;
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
   Error error = config.parseFromJson(wrongArrayJson);
   ASSERT_TRUE(error);
   EXPECT_EQ(error.getCode(), errc::FieldMemberTypeMismatch);
}

TEST(ConfigTypesTests, ErrorsNotArray)
{
   Config config;
   std::string badErrorsJson = R"({
      "key": "root",
      "errors": "not-an-array"
   })";
   Error error = config.parseFromJson(badErrorsJson);
   ASSERT_TRUE(error);
   EXPECT_EQ(error.getCode(), errc::ErrorsNotArray);
}

// Field Type Parsing Tests

TEST(ConfigTypesTests, StringFieldsParsing)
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
   ASSERT_FALSE(error);
   EXPECT_EQ(config.workbench.database.internalDatabase.provider, "postgresql");
   EXPECT_EQ(config.workbench.database.internalDatabase.host, "localhost");
   EXPECT_EQ(config.workbench.database.internalDatabase.username, "testuser");
}

TEST(ConfigTypesTests, BooleanFieldsParsing)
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
   ASSERT_FALSE(error);
   ASSERT_EQ(config.distributedWorkloads.local.userGroupProfiles.sections.size(), 1);
   EXPECT_EQ(
       config.distributedWorkloads.local.userGroupProfiles.sections[0].allowCustomResources,
       true);
}

TEST(ConfigTypesTests, FloatFieldsParsing)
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
   ASSERT_FALSE(error);
   ASSERT_EQ(config.distributedWorkloads.kubernetes.userGroupProfiles.sections.size(), 1);
   EXPECT_EQ(config.distributedWorkloads.kubernetes.userGroupProfiles.sections[0].key, "*");
   EXPECT_EQ(config.distributedWorkloads.kubernetes.userGroupProfiles.sections[0].defaultCpus,
             2.5f);
   EXPECT_EQ(config.distributedWorkloads.kubernetes.userGroupProfiles.sections[0].defaultMemMb,
             4096.0f);
   EXPECT_EQ(config.distributedWorkloads.kubernetes.userGroupProfiles.sections[0].maxCpus,
             8.0f);
}

TEST(ConfigTypesTests, StringArrayFieldsParsing)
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
   ASSERT_FALSE(error);
   ASSERT_EQ(config.distributedWorkloads.kubernetes.userGroupProfiles.sections.size(), 1);
   EXPECT_EQ(config.distributedWorkloads.kubernetes.userGroupProfiles.sections[0]
                 .containerImages.size(), 2);
   ASSERT_EQ(config.distributedWorkloads.kubernetes.userGroupProfiles.sections[0]
                 .containerImages[0], "image1:latest");
   ASSERT_EQ(config.distributedWorkloads.kubernetes.userGroupProfiles.sections[0]
                 .containerImages[1], "image2:v1.0");
   EXPECT_EQ(config.distributedWorkloads.kubernetes.userGroupProfiles.sections[0]
                 .placementConstraints.size(), 2);
   ASSERT_EQ(config.distributedWorkloads.kubernetes.userGroupProfiles.sections[0]
                 .placementConstraints[0], "key1:value1");
   ASSERT_EQ(config.distributedWorkloads.kubernetes.userGroupProfiles.sections[0]
                 .placementConstraints[1], "key2");
}

// Default Values Tests

TEST(ConfigTypesTests, InternalDatabaseDefaultValues)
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
   ASSERT_FALSE(error);

   auto internalDb = config.workbench.database.internalDatabase;
   EXPECT_EQ(internalDb.provider, "sqlite");
   EXPECT_EQ(internalDb.directory, "/var/lib/rstudio-server");
   EXPECT_EQ(internalDb.host, "localhost");
   EXPECT_EQ(internalDb.port, 5432);
   EXPECT_EQ(internalDb.username, "");
   EXPECT_EQ(internalDb.password, "");
   EXPECT_EQ(internalDb.connectionUri, "");
}

TEST(ConfigTypesTests, AuditDatabaseDefaultValues)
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
   ASSERT_FALSE(error);

   auto auditDb = config.workbench.database.auditDatabase;
   EXPECT_EQ(auditDb.provider, "");
   EXPECT_EQ(auditDb.directory, "/var/lib/rstudio-server");
   EXPECT_EQ(auditDb.host, "localhost");
   EXPECT_EQ(auditDb.port, 5432);
   EXPECT_EQ(auditDb.username, "");
   EXPECT_EQ(auditDb.password, "");
   EXPECT_EQ(auditDb.connectionUri, "");
}

TEST(ConfigTypesTests, CustomOauthSectionDefaultValues)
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
   ASSERT_FALSE(error);

   ASSERT_EQ(config.workbench.oauthIntegrations.customOauth.sections.size(), 1);
   auto customOauth = config.workbench.oauthIntegrations.customOauth.sections[0];
   EXPECT_EQ(customOauth.name, "");
   EXPECT_EQ(customOauth.clientId, "");
   EXPECT_EQ(customOauth.clientSecret, "");
   EXPECT_EQ(customOauth.tokenEndpointAuthMethod,
             openid_auth::TokenEndpointAuthMethod::ClientSecretPost);
   EXPECT_EQ(customOauth.authorizeUrl, "");
   EXPECT_EQ(customOauth.tokenUrl, "");
   EXPECT_TRUE(customOauth.scopes.empty());
}

TEST(ConfigTypesTests, SnowflakeIntegrationsSectionDefaultValues)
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
   ASSERT_FALSE(error);

   ASSERT_EQ(config.workbench.oauthIntegrations.snowflakeIntegrations.sections.size(), 1);
   auto snowflake = config.workbench.oauthIntegrations.snowflakeIntegrations.sections[0];
   EXPECT_EQ(snowflake.name, "");
   EXPECT_EQ(snowflake.account, "");
   EXPECT_EQ(snowflake.clientId, "");
   EXPECT_EQ(snowflake.clientSecret, "");
}

TEST(ConfigTypesTests, DatabricksIntegrationSectionDefaultValues)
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
   ASSERT_FALSE(error);

   ASSERT_EQ(config.workbench.oauthIntegrations.databricksIntegration.sections.size(), 1);
   auto databricks = config.workbench.oauthIntegrations.databricksIntegration.sections[0];
   EXPECT_EQ(databricks.name, "");
   EXPECT_EQ(databricks.clientId, "");
   EXPECT_EQ(databricks.clientSecret, "");
   EXPECT_EQ(databricks.url, "");
}

TEST(ConfigTypesTests, KubernetesResourceProfilesSectionDefaultValues)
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
   ASSERT_FALSE(error);

   ASSERT_EQ(config.distributedWorkloads.kubernetes.resourceProfiles.sections.size(), 1);
   auto resourceProfile = config.distributedWorkloads.kubernetes.resourceProfiles.sections[0];
   EXPECT_EQ(resourceProfile.name, "");
   EXPECT_EQ(resourceProfile.cpus, 0);
   EXPECT_EQ(resourceProfile.cpusRequest, 0);
   EXPECT_EQ(resourceProfile.memMb, 0);
   EXPECT_EQ(resourceProfile.memMbRequest, 0);
   EXPECT_EQ(resourceProfile.nvidiaGpus, 0);
   EXPECT_EQ(resourceProfile.amdGpus, 0);
   EXPECT_TRUE(resourceProfile.placementConstraints.empty());
}

TEST(ConfigTypesTests, KubernetesUserGroupProfilesSectionDefaultValues)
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
   ASSERT_FALSE(error);

   ASSERT_EQ(config.distributedWorkloads.kubernetes.userGroupProfiles.sections.size(), 1);
   auto userGroupProfile =
       config.distributedWorkloads.kubernetes.userGroupProfiles.sections[0];
   EXPECT_EQ(userGroupProfile.allowCustomResources, true);
   EXPECT_EQ(userGroupProfile.defaultCpus, 0);
   EXPECT_EQ(userGroupProfile.maxCpus, 0);
   EXPECT_EQ(userGroupProfile.maxCpusRequest, 0);
   EXPECT_EQ(userGroupProfile.cpuRequestRatio, 1.0f);
   EXPECT_EQ(userGroupProfile.defaultMemMb, 0);
   EXPECT_EQ(userGroupProfile.defaultMemMbRequest, 0);
   EXPECT_EQ(userGroupProfile.maxMemMb, 0);
   EXPECT_EQ(userGroupProfile.maxMemMbRequest, 0);
   EXPECT_EQ(userGroupProfile.memoryRequestRatio, 1.0f);
   EXPECT_EQ(userGroupProfile.defaultNvidiaGpus, 0);
   EXPECT_EQ(userGroupProfile.maxNvidiaGpus, 0);
   EXPECT_EQ(userGroupProfile.defaultAmdGpus, 0);
   EXPECT_EQ(userGroupProfile.maxAmdGpus, 0);
   EXPECT_TRUE(userGroupProfile.containerImages.empty());
   EXPECT_EQ(userGroupProfile.defaultContainerImage, "");
   EXPECT_EQ(userGroupProfile.allowUnknownImages, true);
   EXPECT_TRUE(userGroupProfile.placementConstraints.empty());
   EXPECT_TRUE(userGroupProfile.jobJsonOverrides.empty());
   EXPECT_TRUE(userGroupProfile.resourceProfiles.empty());
}

TEST(ConfigTypesTests, SlurmResourceProfilesSectionDefaultValues)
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
   ASSERT_FALSE(error);

   ASSERT_EQ(config.distributedWorkloads.slurm.resourceProfiles.sections.size(), 1);
   auto resourceProfile = config.distributedWorkloads.slurm.resourceProfiles.sections[0];
   EXPECT_EQ(resourceProfile.name, "");
   EXPECT_EQ(resourceProfile.cpus, 0);
   EXPECT_EQ(resourceProfile.memMb, 0);
   EXPECT_EQ(resourceProfile.gpus, 0);
   EXPECT_EQ(resourceProfile.partition, "");
}

TEST(ConfigTypesTests, SlurmUserGroupProfilesSectionDefaultValues)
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
   ASSERT_FALSE(error);

   ASSERT_EQ(config.distributedWorkloads.slurm.userGroupProfiles.sections.size(), 1);
   auto userGroupProfile = config.distributedWorkloads.slurm.userGroupProfiles.sections[0];
   EXPECT_EQ(userGroupProfile.allowCustomResources, true);
   EXPECT_EQ(userGroupProfile.defaultCpus, 0);
   EXPECT_EQ(userGroupProfile.defaultMemMb, 0);
   EXPECT_EQ(userGroupProfile.maxCpus, 0);
   EXPECT_EQ(userGroupProfile.maxMemMb, 0);
   EXPECT_EQ(userGroupProfile.defaultGpus, 0);
   EXPECT_EQ(userGroupProfile.maxGpus, 0);
   EXPECT_TRUE(userGroupProfile.allowedPartitions.empty());
   EXPECT_EQ(userGroupProfile.defaultPartition, "");
   EXPECT_TRUE(userGroupProfile.resourceProfiles.empty());
   EXPECT_EQ(userGroupProfile.singularityImageDirectory, "");
   EXPECT_EQ(userGroupProfile.defaultSingularityImage, "default.simg");
}

TEST(ConfigTypesTests, LocalResourceProfilesSectionDefaultValues)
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
   ASSERT_FALSE(error);

   ASSERT_EQ(config.distributedWorkloads.local.resourceProfiles.sections.size(), 1);
   auto resourceProfile = config.distributedWorkloads.local.resourceProfiles.sections[0];
   EXPECT_EQ(resourceProfile.name, "");
   EXPECT_EQ(resourceProfile.cpus, 0);
   EXPECT_EQ(resourceProfile.memMb, 0);
}

TEST(ConfigTypesTests, LocalUserGroupProfilesSectionDefaultValues)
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
   ASSERT_FALSE(error);

   ASSERT_EQ(config.distributedWorkloads.local.userGroupProfiles.sections.size(), 1);
   auto userGroupProfile = config.distributedWorkloads.local.userGroupProfiles.sections[0];
   EXPECT_EQ(userGroupProfile.allowCustomResources, false);
   EXPECT_EQ(userGroupProfile.defaultCpus, 0);
   EXPECT_EQ(userGroupProfile.defaultMemMb, 0);
   EXPECT_EQ(userGroupProfile.maxCpus, 0);
   EXPECT_EQ(userGroupProfile.maxMemMb, 0);
   EXPECT_TRUE(userGroupProfile.resourceProfiles.empty());
}

// Section Key Assignment Tests

TEST(ConfigTypesTests, SectionKeysCorrectlyAssigned)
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
   ASSERT_FALSE(error);

   EXPECT_EQ(config.key, "root");
   EXPECT_EQ(config.distributedWorkloads.key, "distributedWorkloads");
   EXPECT_EQ(config.distributedWorkloads.kubernetes.key, "kubernetes");
   EXPECT_EQ(config.distributedWorkloads.kubernetes.userGroupProfiles.key, "userGroupProfiles");
   EXPECT_EQ(config.distributedWorkloads.kubernetes.resourceProfiles.key, "resourceProfiles");
   EXPECT_EQ(config.workbench.key, "workbench");
   EXPECT_EQ(config.workbench.oauthIntegrations.key, "oauthIntegrations");
   EXPECT_EQ(config.workbench.oauthIntegrations.snowflakeIntegrations.key,
             "snowflakeIntegrations");

   ASSERT_EQ(config.distributedWorkloads.kubernetes.userGroupProfiles.sections.size(), 1);
   EXPECT_EQ(config.distributedWorkloads.kubernetes.userGroupProfiles.sections[0].key,
             "global-profile");
   ASSERT_EQ(config.distributedWorkloads.kubernetes.resourceProfiles.sections.size(), 2);
   EXPECT_EQ(config.distributedWorkloads.kubernetes.resourceProfiles.sections[0].key,
             "small-profile");
   EXPECT_EQ(config.distributedWorkloads.kubernetes.resourceProfiles.sections[1].key,
             "large-profile");
   ASSERT_EQ(config.workbench.oauthIntegrations.snowflakeIntegrations.sections.size(), 1);
   EXPECT_EQ(config.workbench.oauthIntegrations.snowflakeIntegrations.sections[0].key,
             "snowflake-account-1");
}

// Multi-valued Sections Tests

TEST(ConfigTypesTests, MultipleSectionsOfSameType)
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
   ASSERT_FALSE(error);

   auto& userProfiles = config.distributedWorkloads.slurm.userGroupProfiles.sections;
   EXPECT_EQ(userProfiles.size(), 3);

   EXPECT_EQ(userProfiles[0].key, "*");
   EXPECT_EQ(userProfiles[0].defaultCpus, 2.0f);
   EXPECT_EQ(userProfiles[0].maxMemMb, 8192.0f);
   EXPECT_EQ(userProfiles[0].allowedPartitions.size(), 2);
   ASSERT_EQ(userProfiles[0].allowedPartitions[0], "general");
   ASSERT_EQ(userProfiles[0].allowedPartitions[1], "gpu");

   EXPECT_EQ(userProfiles[1].key, "@developers");
   EXPECT_EQ(userProfiles[1].defaultCpus, 4.0f);
   EXPECT_EQ(userProfiles[1].maxCpus, 16.0f);

   EXPECT_EQ(userProfiles[2].key, "john.doe");
   EXPECT_EQ(userProfiles[2].maxCpus, 32.0f);
   EXPECT_EQ(userProfiles[2].defaultSingularityImage, "custom.sif");

   auto& resourceProfiles = config.distributedWorkloads.slurm.resourceProfiles.sections;
   EXPECT_EQ(resourceProfiles.size(), 2);

   EXPECT_EQ(resourceProfiles[0].key, "small");
   EXPECT_EQ(resourceProfiles[0].cpus, 1.0f);
   EXPECT_EQ(resourceProfiles[0].memMb, 1024.0f);

   EXPECT_EQ(resourceProfiles[1].key, "medium");
   EXPECT_EQ(resourceProfiles[1].cpus, 4.0f);
   EXPECT_EQ(resourceProfiles[1].memMb, 8192.0f);
   EXPECT_EQ(resourceProfiles[1].partition, "general");
}

// Validation Errors Tests

TEST(ConfigTypesTests, SectionLevelValidationErrors)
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
   ASSERT_FALSE(error);

   auto& internalDb = config.workbench.database.internalDatabase;

   ASSERT_TRUE(internalDb.hasValidationErrors());
   EXPECT_EQ(internalDb.validationErrors.size(), 2);

   EXPECT_EQ(internalDb.validationErrors[0].level, validation::ValidationErrorLevel::Error);
   EXPECT_EQ(internalDb.validationErrors[0].error.getCode(), validation::errc::Constraint);
   EXPECT_EQ(internalDb.validationErrors[0].error.getProperty("message"),
             "This is a constraint error");

   EXPECT_EQ(internalDb.validationErrors[1].level, validation::ValidationErrorLevel::Warning);
   EXPECT_EQ(internalDb.validationErrors[1].error.getCode(), validation::errc::UnrecognizedKey);
   EXPECT_EQ(internalDb.validationErrors[1].error.getProperty("message"),
             "This is a unrecognized key error");
}

TEST(ConfigTypesTests, SectionLevelErrorsOnlyApplyToTheirSection)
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
   ASSERT_FALSE(error);

   auto& internalDb = config.workbench.database.internalDatabase;

   ASSERT_TRUE(internalDb.hasValidationErrors());
   EXPECT_EQ(internalDb.validationErrors.size(), 1);

   EXPECT_EQ(internalDb.validationErrors[0].level, validation::ValidationErrorLevel::Error);
   EXPECT_EQ(internalDb.validationErrors[0].error.getCode(), validation::errc::Constraint);
   EXPECT_EQ(internalDb.validationErrors[0].error.getProperty("message"),
             "This is a constraint error");

   auto& auditDb = config.workbench.database.auditDatabase;

   ASSERT_TRUE(auditDb.hasValidationErrors());
   EXPECT_EQ(auditDb.validationErrors.size(), 1);

   EXPECT_EQ(auditDb.validationErrors[0].level, validation::ValidationErrorLevel::Warning);
   EXPECT_EQ(auditDb.validationErrors[0].error.getCode(), validation::errc::UnrecognizedKey);
   EXPECT_EQ(auditDb.validationErrors[0].error.getProperty("message"),
             "This is a unrecognized key error");
}

TEST(ConfigTypesTests, FieldLevelValidationErrors)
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
   ASSERT_FALSE(error);

   auto& kubeProfile = config.distributedWorkloads.kubernetes.userGroupProfiles.sections[0];
   ASSERT_TRUE(kubeProfile.hasValidationErrors());
   EXPECT_EQ(kubeProfile.validationErrors.size(), 2);
   EXPECT_EQ(kubeProfile.validationErrors[0].error.getCode(), validation::errc::Constraint);
   EXPECT_EQ(kubeProfile.validationErrors[1].error.getCode(), validation::errc::Constraint);
   EXPECT_EQ(kubeProfile.defaultCpus, 2.0f);
   EXPECT_EQ(kubeProfile.maxMemMb, 16384.0f);
}

TEST(ConfigTypesTests, RootLevelValidationErrors)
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
   ASSERT_FALSE(error);

   ASSERT_TRUE(config.hasValidationErrors());
   EXPECT_EQ(config.validationErrors.size(), 1);
   EXPECT_EQ(config.validationErrors[0].error.getCode(), validation::errc::VersionMismatch);
}

// hasCriticalValidationErrors Function Tests

TEST(ConfigTypesTests, NoCriticalValidationErrors_NoValidationErrorsReturnsFalse)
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
   ASSERT_FALSE(error);

   EXPECT_FALSE(config.hasCriticalValidationErrors());
   EXPECT_FALSE(config.workbench.hasCriticalValidationErrors());
   EXPECT_FALSE(config.workbench.database.hasCriticalValidationErrors());
   EXPECT_FALSE(config.workbench.database.internalDatabase.hasCriticalValidationErrors());
}

TEST(ConfigTypesTests, NoCriticalValidationErrors_OnlyWarningsAndInfoReturnFalse)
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
   ASSERT_FALSE(error);

   EXPECT_FALSE(config.hasCriticalValidationErrors());
   EXPECT_FALSE(config.workbench.database.internalDatabase.hasCriticalValidationErrors());

   EXPECT_TRUE(config.hasValidationErrors());
   EXPECT_TRUE(config.workbench.database.internalDatabase.hasValidationErrors());
}

TEST(ConfigTypesTests, HasCriticalValidationErrors_OnlyErrorLevelReturnsTrue)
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
   ASSERT_FALSE(error);

   EXPECT_TRUE(config.workbench.database.internalDatabase.hasCriticalValidationErrors());
   EXPECT_TRUE(config.workbench.database.internalDatabase.hasValidationErrors());
}

TEST(ConfigTypesTests, HasCriticalValidationErrors_MixedErrorLevelsWithErrorsPresentReturnsTrue)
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
   ASSERT_FALSE(error);

   EXPECT_FALSE(config.hasCriticalValidationErrors());

   auto& kubeProfile = config.distributedWorkloads.kubernetes.userGroupProfiles.sections[0];
   EXPECT_TRUE(kubeProfile.hasCriticalValidationErrors());
   EXPECT_TRUE(kubeProfile.hasValidationErrors());

   ASSERT_EQ(kubeProfile.validationErrors.size(), 3);
   EXPECT_EQ(kubeProfile.validationErrors[0].level, validation::ValidationErrorLevel::Warning);
   EXPECT_EQ(kubeProfile.validationErrors[1].level, validation::ValidationErrorLevel::Error);
   EXPECT_EQ(kubeProfile.validationErrors[2].level, validation::ValidationErrorLevel::Info);
}

TEST(ConfigTypesTests, HasCriticalValidationErrors_DifferentSectionTypesWithCriticalErrors)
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
   ASSERT_FALSE(error);

   auto& snowflakeSection =
       config.workbench.oauthIntegrations.snowflakeIntegrations.sections[0];
   EXPECT_TRUE(snowflakeSection.hasCriticalValidationErrors());
   EXPECT_TRUE(snowflakeSection.hasValidationErrors());

   auto& slurmProfile = config.distributedWorkloads.slurm.resourceProfiles.sections[0];
   EXPECT_FALSE(slurmProfile.hasCriticalValidationErrors());
   EXPECT_TRUE(slurmProfile.hasValidationErrors());
}

TEST(ConfigTypesTests, HasCriticalValidationErrors_HierarchicalErrorPropagationBehavior)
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
   ASSERT_FALSE(error);

   EXPECT_FALSE(config.distributedWorkloads.hasCriticalValidationErrors());
   EXPECT_TRUE(config.distributedWorkloads.hasValidationErrors());

   auto& localProfile = config.distributedWorkloads.local.userGroupProfiles.sections[0];
   EXPECT_TRUE(localProfile.hasCriticalValidationErrors());
   EXPECT_TRUE(localProfile.hasValidationErrors());
}

TEST(ConfigTypesTests, HasCriticalValidationErrors_EmptyErrorsArrayReturnsFalse)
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
   ASSERT_FALSE(error);

   EXPECT_FALSE(config.hasCriticalValidationErrors());
   EXPECT_FALSE(config.hasValidationErrors());
   EXPECT_FALSE(config.workbench.database.internalDatabase.hasCriticalValidationErrors());
   EXPECT_FALSE(config.workbench.database.internalDatabase.hasValidationErrors());
}

// OAuth Token Endpoint Auth Method Field Tests

TEST(ConfigTypesTests, OAuthTokenEndpointAuthMethod_ClientSecretPost)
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
   ASSERT_FALSE(error);

   ASSERT_EQ(config.workbench.oauthIntegrations.customOauth.sections.size(), 1);
   auto customOauth = config.workbench.oauthIntegrations.customOauth.sections[0];
   EXPECT_EQ(customOauth.tokenEndpointAuthMethod,
             openid_auth::TokenEndpointAuthMethod::ClientSecretPost);
}

TEST(ConfigTypesTests, OAuthTokenEndpointAuthMethod_ClientSecretBasic)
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
   ASSERT_FALSE(error);

   ASSERT_EQ(config.workbench.oauthIntegrations.customOauth.sections.size(), 1);
   auto customOauth = config.workbench.oauthIntegrations.customOauth.sections[0];
   EXPECT_EQ(customOauth.tokenEndpointAuthMethod,
             openid_auth::TokenEndpointAuthMethod::ClientSecretBasic);
}

TEST(ConfigTypesTests, OAuthTokenEndpointAuthMethod_DefaultsToClientSecretPost)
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
   ASSERT_FALSE(error);

   ASSERT_EQ(config.workbench.oauthIntegrations.customOauth.sections.size(), 1);
   auto customOauth = config.workbench.oauthIntegrations.customOauth.sections[0];
   EXPECT_EQ(customOauth.tokenEndpointAuthMethod,
             openid_auth::TokenEndpointAuthMethod::ClientSecretPost);
}

// OAuth Integrations Multi-valued Sections Tests

TEST(ConfigTypesTests, MultipleOAuthIntegrationSections)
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
   ASSERT_FALSE(error);

   auto& snowflakeIntegrations =
       config.workbench.oauthIntegrations.snowflakeIntegrations.sections;
   EXPECT_EQ(snowflakeIntegrations.size(), 2);

   EXPECT_EQ(snowflakeIntegrations[0].key, "prod-account");
   EXPECT_EQ(snowflakeIntegrations[0].name, "Production Snowflake");
   EXPECT_EQ(snowflakeIntegrations[0].account, "abc123.us-east-1");
   EXPECT_EQ(snowflakeIntegrations[0].clientId, "prod-client-id");
   EXPECT_EQ(snowflakeIntegrations[0].clientSecret, "prod-secret"); // pragma: allowlist secret

   EXPECT_EQ(snowflakeIntegrations[1].key, "dev-account");
   EXPECT_EQ(snowflakeIntegrations[1].account, "def456.us-west-2");
   EXPECT_EQ(snowflakeIntegrations[1].clientId, "dev-client-id");

   auto& databricksIntegrations =
       config.workbench.oauthIntegrations.databricksIntegration.sections;
   EXPECT_EQ(databricksIntegrations.size(), 1);
   EXPECT_EQ(databricksIntegrations[0].key, "main-workspace");
   EXPECT_EQ(databricksIntegrations[0].name, "Main Databricks Workspace");
   EXPECT_EQ(databricksIntegrations[0].url, "https://dbc-12345678-9abc.cloud.databricks.com");

   auto& customOauth = config.workbench.oauthIntegrations.customOauth.sections;
   EXPECT_EQ(customOauth.size(), 1);
   EXPECT_EQ(customOauth[0].key, "github-oauth");
   EXPECT_EQ(customOauth[0].name, "GitHub Integration");
   EXPECT_EQ(customOauth[0].tokenEndpointAuthMethod,
             openid_auth::TokenEndpointAuthMethod::ClientSecretPost);
   EXPECT_EQ(customOauth[0].authorizeUrl, "https://github.com/login/oauth/authorize");
   EXPECT_EQ(customOauth[0].tokenUrl, "https://github.com/login/oauth/access_token");
   EXPECT_EQ(customOauth[0].scopes.size(), 2);
   ASSERT_EQ(customOauth[0].scopes[0], "repo");
   ASSERT_EQ(customOauth[0].scopes[1], "user");
}

// Complex Nested Configuration Tests

TEST(ConfigTypesTests, FullRealisticConfiguration)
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
   ASSERT_FALSE(error);

   EXPECT_EQ(config.key, "root");
   ASSERT_EQ(config.distributedWorkloads.kubernetes.userGroupProfiles.sections.size(), 1);
   ASSERT_EQ(config.distributedWorkloads.kubernetes.resourceProfiles.sections.size(), 2);
   EXPECT_EQ(config.workbench.database.internalDatabase.provider, "postgresql");
   EXPECT_EQ(config.workbench.database.internalDatabase.host, "db.company.com");
   EXPECT_EQ(config.workbench.database.internalDatabase.port, 5432.0f);

   auto& resourceProfiles = config.distributedWorkloads.kubernetes.resourceProfiles.sections;
   EXPECT_EQ(resourceProfiles[0].key, "small");
   EXPECT_EQ(resourceProfiles[0].cpus, 1.0f);
   EXPECT_EQ(resourceProfiles[0].memMb, 1024.0f);
   EXPECT_EQ(resourceProfiles[1].key, "large");
   EXPECT_EQ(resourceProfiles[1].cpus, 8.0f);
   EXPECT_EQ(resourceProfiles[1].memMb, 16384.0f);
   EXPECT_EQ(resourceProfiles[1].nvidiaGpus, 1.0f);
}

} // namespace tests
} // namespace admin_ui
} // namespace server
} // namespace rstudio
