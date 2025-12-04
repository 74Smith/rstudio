/*
 * ConfigValuesTests.hpp
 *
 * Copyright (C) 2025 by Posit Software, PBC
 *
 * Unless you have received this program directly from Posit Software pursuant
 * to the terms of a commercial license agreement with Posit Software, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

#include "ConfigTypes.gen.hpp"
#include "ConfigTypesErrors.hpp"
#include <gtest/gtest.h>
#include "TestConfigSchema.hpp"

#include <shared_core/json/Json.hpp>

using namespace rstudio::core;
using namespace rstudio::core::json;
using namespace rstudio::server::admin_ui;
using namespace rstudio::server::admin_ui::config;

namespace rstudio {
namespace server {
namespace admin_ui {
namespace tests {

TEST(ConfigValues, ConfigValuesMatchValuesInFullJsonSchema)
{
      Config config;
      Error error = config.parseFromJson(FULL_CONFIG_SCHEMA_JSON);
      ASSERT_FALSE(error);

      // Verify root config
      EXPECT_EQ(config.key, "root");

      // Verify DistributedWorkloads section
      EXPECT_EQ(config.distributedWorkloads.key, "distributedWorkloads");

      // Verify Local workloads
      EXPECT_EQ(config.distributedWorkloads.local.key, "local");

      // Verify Local User Group Profiles
      EXPECT_EQ(config.distributedWorkloads.local.userGroupProfiles.key, "userGroupProfiles");
      ASSERT_EQ(config.distributedWorkloads.local.userGroupProfiles.sections.size(), 2);

      // Check first local user group profile
      auto& localProfile1 = config.distributedWorkloads.local.userGroupProfiles.sections[0];
      EXPECT_EQ(localProfile1.key, "local-userGroupProfiles-1");
      EXPECT_EQ(localProfile1.allowCustomResources, true);
      EXPECT_EQ(localProfile1.defaultCpus, 1);
      EXPECT_EQ(localProfile1.defaultMemMb, 2);
      EXPECT_EQ(localProfile1.maxCpus, 3);
      EXPECT_EQ(localProfile1.maxMemMb, 4);
      ASSERT_EQ(localProfile1.resourceProfiles.size(), 1);
      EXPECT_EQ(localProfile1.resourceProfiles[0], "local-resourceProfiles-1");

      // Check second local user group profile
      auto& localProfile2 = config.distributedWorkloads.local.userGroupProfiles.sections[1];
      EXPECT_EQ(localProfile2.key, "local-userGroupProfiles-2");
      EXPECT_EQ(localProfile2.allowCustomResources, false);
      EXPECT_EQ(localProfile2.defaultCpus, 5);
      EXPECT_EQ(localProfile2.defaultMemMb, 6);
      EXPECT_EQ(localProfile2.maxCpus, 7);
      EXPECT_EQ(localProfile2.maxMemMb, 8);
      ASSERT_EQ(localProfile2.resourceProfiles.size(), 1);
      EXPECT_EQ(localProfile2.resourceProfiles[0], "local-resourceProfiles-2");

      // Verify Local Resource Profiles
      EXPECT_EQ(config.distributedWorkloads.local.resourceProfiles.key, "resourceProfiles");
      ASSERT_EQ(config.distributedWorkloads.local.resourceProfiles.sections.size(), 2);

      // Check first local resource profile
      auto& localResource1 = config.distributedWorkloads.local.resourceProfiles.sections[0];
      EXPECT_EQ(localResource1.key, "local-resourceProfiles-1");
      EXPECT_EQ(localResource1.name, "local-resourceProfiles-1-name");
      EXPECT_EQ(localResource1.cpus, 9);
      EXPECT_EQ(localResource1.memMb, 10);

      // Check second local resource profile
      auto& localResource2 = config.distributedWorkloads.local.resourceProfiles.sections[1];
      EXPECT_EQ(localResource2.key, "local-resourceProfiles-2");
      EXPECT_EQ(localResource2.name, "local-resourceProfiles-2-name");
      EXPECT_EQ(localResource2.cpus, 11);
      EXPECT_EQ(localResource2.memMb, 12);

      // Verify SLURM workloads
      EXPECT_EQ(config.distributedWorkloads.slurm.key, "slurm");

      // Verify SLURM User Group Profiles
      EXPECT_EQ(config.distributedWorkloads.slurm.userGroupProfiles.key, "userGroupProfiles");
      ASSERT_EQ(config.distributedWorkloads.slurm.userGroupProfiles.sections.size(), 1);

      // Check SLURM user group profile
      auto& slurmProfile1 = config.distributedWorkloads.slurm.userGroupProfiles.sections[0];
      EXPECT_EQ(slurmProfile1.key, "slurm-userGroupProfiles-1");
      EXPECT_EQ(slurmProfile1.allowCustomResources, true);
      EXPECT_EQ(slurmProfile1.defaultCpus, 13);
      EXPECT_EQ(slurmProfile1.defaultMemMb, 14);
      EXPECT_EQ(slurmProfile1.maxCpus, 15);
      EXPECT_EQ(slurmProfile1.maxMemMb, 16);
      EXPECT_EQ(slurmProfile1.defaultGpus, 17);
      EXPECT_EQ(slurmProfile1.maxGpus, 18);
      ASSERT_EQ(slurmProfile1.allowedPartitions.size(), 2);
      EXPECT_EQ(slurmProfile1.allowedPartitions[0], "partition-1");
      EXPECT_EQ(slurmProfile1.allowedPartitions[1], "partition-2");
      EXPECT_EQ(slurmProfile1.defaultPartition, "partition-1");
      ASSERT_EQ(slurmProfile1.resourceProfiles.size(), 1);
      EXPECT_EQ(slurmProfile1.resourceProfiles[0], "slurm-resourceProfiles-1");
      EXPECT_EQ(slurmProfile1.singularityImageDirectory, "/opt/singularity/images");
      EXPECT_EQ(slurmProfile1.defaultSingularityImage, "slurm-default.simg");

      // Verify SLURM Resource Profiles
      EXPECT_EQ(config.distributedWorkloads.slurm.resourceProfiles.key, "resourceProfiles");
      ASSERT_EQ(config.distributedWorkloads.slurm.resourceProfiles.sections.size(), 1);

      // Check SLURM resource profile
      auto& slurmResource1 = config.distributedWorkloads.slurm.resourceProfiles.sections[0];
      EXPECT_EQ(slurmResource1.key, "slurm-resourceProfiles-1");
      EXPECT_EQ(slurmResource1.name, "slurm-resourceProfiles-1-name");
      EXPECT_EQ(slurmResource1.cpus, 19);
      EXPECT_EQ(slurmResource1.memMb, 20);
      EXPECT_EQ(slurmResource1.gpus, 21);
      EXPECT_EQ(slurmResource1.partition, "partition-1");

      // Verify Kubernetes workloads
      EXPECT_EQ(config.distributedWorkloads.kubernetes.key, "kubernetes");

      // Verify Kubernetes User Group Profiles
      EXPECT_EQ(config.distributedWorkloads.kubernetes.userGroupProfiles.key, "userGroupProfiles");
      ASSERT_EQ(config.distributedWorkloads.kubernetes.userGroupProfiles.sections.size(), 1);

      // Check Kubernetes user group profile
      auto& kubeProfile1 = config.distributedWorkloads.kubernetes.userGroupProfiles.sections[0];
      EXPECT_EQ(kubeProfile1.key, "kubernetes-userGroupProfiles-1");
      EXPECT_EQ(kubeProfile1.allowCustomResources, false);
      EXPECT_EQ(kubeProfile1.defaultCpus, 22);
      EXPECT_EQ(kubeProfile1.maxCpus, 23);
      EXPECT_EQ(kubeProfile1.maxCpusRequest, 24);
      EXPECT_EQ(kubeProfile1.cpuRequestRatio, 0.5f);
      EXPECT_EQ(kubeProfile1.defaultMemMb, 25);
      EXPECT_EQ(kubeProfile1.defaultMemMbRequest, 26);
      EXPECT_EQ(kubeProfile1.maxMemMb, 27);
      EXPECT_EQ(kubeProfile1.maxMemMbRequest, 28);
      EXPECT_EQ(kubeProfile1.memoryRequestRatio, 0.75f);
      EXPECT_EQ(kubeProfile1.defaultNvidiaGpus, 29);
      EXPECT_EQ(kubeProfile1.maxNvidiaGpus, 30);
      EXPECT_EQ(kubeProfile1.defaultAmdGpus, 31);
      EXPECT_EQ(kubeProfile1.maxAmdGpus, 32);
      ASSERT_EQ(kubeProfile1.containerImages.size(), 2);
      EXPECT_EQ(kubeProfile1.containerImages[0], "kube-image-1");
      EXPECT_EQ(kubeProfile1.containerImages[1], "kube-image-2");
      EXPECT_EQ(kubeProfile1.defaultContainerImage, "kube-image-1");
      EXPECT_EQ(kubeProfile1.allowUnknownImages, false);

      // Verify Kubernetes Resource Profiles
      EXPECT_EQ(config.distributedWorkloads.kubernetes.resourceProfiles.key, "resourceProfiles");
      ASSERT_EQ(config.distributedWorkloads.kubernetes.resourceProfiles.sections.size(), 1);

      // Check Kubernetes resource profile
      auto& kubeResource1 = config.distributedWorkloads.kubernetes.resourceProfiles.sections[0];
      EXPECT_EQ(kubeResource1.key, "kubernetes-resourceProfiles-1");
      EXPECT_EQ(kubeResource1.name, "kubernetes-resourceProfiles-1-name");
      EXPECT_EQ(kubeResource1.cpus, 33);
      EXPECT_EQ(kubeResource1.memMb, 34);
      EXPECT_EQ(kubeResource1.nvidiaGpus, 36);
      EXPECT_EQ(kubeResource1.amdGpus, 37);

      // Verify Workbench section
      EXPECT_EQ(config.workbench.key, "workbench");

      // Verify Database section
      EXPECT_EQ(config.workbench.database.key, "database");

      // Verify Internal Database
      EXPECT_EQ(config.workbench.database.internalDatabase.key, "internalDatabase");
      EXPECT_EQ(config.workbench.database.internalDatabase.provider, "sqlite");
      EXPECT_EQ(config.workbench.database.internalDatabase.directory, "/var/lib/rstudio-server/db1");
      EXPECT_EQ(config.workbench.database.internalDatabase.host, "db1-host");
      EXPECT_EQ(config.workbench.database.internalDatabase.port, 38);
      EXPECT_EQ(config.workbench.database.internalDatabase.username, "db1-user");
      EXPECT_EQ(config.workbench.database.internalDatabase.password, "db1-password"); // pragma: allowlist secret
      EXPECT_EQ(config.workbench.database.internalDatabase.connectionUri, "db1-uri");

      // Verify Audit Database
      EXPECT_EQ(config.workbench.database.auditDatabase.key, "auditDatabase");
      EXPECT_EQ(config.workbench.database.auditDatabase.provider, "postgresql");
      EXPECT_EQ(config.workbench.database.auditDatabase.directory, "/var/lib/rstudio-server/db2");
      EXPECT_EQ(config.workbench.database.auditDatabase.host, "db2-host");
      EXPECT_EQ(config.workbench.database.auditDatabase.port, 39);
      EXPECT_EQ(config.workbench.database.auditDatabase.username, "db2-user");
      EXPECT_EQ(config.workbench.database.auditDatabase.password, "db2-password"); // pragma: allowlist secret
      EXPECT_EQ(config.workbench.database.auditDatabase.connectionUri, "db2-uri");

      // Verify OAuth Integrations
      EXPECT_EQ(config.workbench.oauthIntegrations.key, "oauthIntegrations");

      // Verify Databricks Integration
      EXPECT_EQ(config.workbench.oauthIntegrations.databricksIntegration.key, "databricksIntegration");
      ASSERT_EQ(config.workbench.oauthIntegrations.databricksIntegration.sections.size(), 1);

      auto& databricksInteg1 = config.workbench.oauthIntegrations.databricksIntegration.sections[0];
      EXPECT_EQ(databricksInteg1.key, "databricksIntegration-1");
      EXPECT_EQ(databricksInteg1.name, "databricks-name-1");
      EXPECT_EQ(databricksInteg1.url, "https://databricks-1");
      EXPECT_EQ(databricksInteg1.clientId, "databricks-client-id-1");
      EXPECT_EQ(databricksInteg1.clientSecret, "databricks-client-secret-1"); // pragma: allowlist secret

      // Verify Snowflake OAuth Integrations
      EXPECT_EQ(config.workbench.oauthIntegrations.snowflakeIntegrations.key, "snowflakeIntegrations");
      ASSERT_EQ(config.workbench.oauthIntegrations.snowflakeIntegrations.sections.size(), 1);

      auto& snowflakeInteg1 = config.workbench.oauthIntegrations.snowflakeIntegrations.sections[0];
      EXPECT_EQ(snowflakeInteg1.key, "snowflakeIntegrations-1");
      EXPECT_EQ(snowflakeInteg1.name, "snowflake-name-1");
      EXPECT_EQ(snowflakeInteg1.account, "snowflake-account-1");
      EXPECT_EQ(snowflakeInteg1.clientId, "snowflake-client-id-1");
      EXPECT_EQ(snowflakeInteg1.clientSecret, "snowflake-client-secret-1"); // pragma: allowlist secret

      // Verify Custom OAuth
      EXPECT_EQ(config.workbench.oauthIntegrations.customOauth.key, "customOauth");
      ASSERT_EQ(config.workbench.oauthIntegrations.customOauth.sections.size(), 1);

      auto& customOauth1 = config.workbench.oauthIntegrations.customOauth.sections[0];
      EXPECT_EQ(customOauth1.key, "customOauth-1");
      EXPECT_EQ(customOauth1.name, "custom-oauth-name-1");
      EXPECT_EQ(customOauth1.clientId, "custom-oauth-client-id-1");
      EXPECT_EQ(customOauth1.clientSecret, "custom-oauth-client-secret-1"); // pragma: allowlist secret
      EXPECT_EQ(customOauth1.authorizeUrl, "https://custom-oauth-authorize-1");
      EXPECT_EQ(customOauth1.tokenUrl, "https://custom-oauth-token-1");
      ASSERT_EQ(customOauth1.scopes.size(), 2);
      EXPECT_EQ(customOauth1.scopes[0], "scope-1");
      EXPECT_EQ(customOauth1.scopes[1], "scope-2");

      // Verify no validation errors occurred
      EXPECT_TRUE(config.validationErrors.empty());
      EXPECT_TRUE(config.distributedWorkloads.validationErrors.empty());
      EXPECT_TRUE(config.distributedWorkloads.local.validationErrors.empty());
      EXPECT_TRUE(config.distributedWorkloads.local.userGroupProfiles.validationErrors.empty());
      EXPECT_TRUE(config.distributedWorkloads.local.resourceProfiles.validationErrors.empty());
      EXPECT_TRUE(config.distributedWorkloads.slurm.validationErrors.empty());
      EXPECT_TRUE(config.distributedWorkloads.slurm.userGroupProfiles.validationErrors.empty());
      EXPECT_TRUE(config.distributedWorkloads.slurm.resourceProfiles.validationErrors.empty());
      EXPECT_TRUE(config.distributedWorkloads.kubernetes.validationErrors.empty());
      EXPECT_TRUE(config.distributedWorkloads.kubernetes.userGroupProfiles.validationErrors.empty());
      EXPECT_TRUE(config.distributedWorkloads.kubernetes.resourceProfiles.validationErrors.empty());
      EXPECT_TRUE(config.workbench.validationErrors.empty());
      EXPECT_TRUE(config.workbench.database.validationErrors.empty());
      EXPECT_TRUE(config.workbench.database.internalDatabase.validationErrors.empty());
      EXPECT_TRUE(config.workbench.database.auditDatabase.validationErrors.empty());
      EXPECT_TRUE(config.workbench.oauthIntegrations.validationErrors.empty());
      EXPECT_TRUE(config.workbench.oauthIntegrations.databricksIntegration.validationErrors.empty());
      EXPECT_TRUE(config.workbench.oauthIntegrations.snowflakeIntegrations.validationErrors.empty());
      EXPECT_TRUE(config.workbench.oauthIntegrations.customOauth.validationErrors.empty());

      // Verify individual section validation errors are empty
      for (const auto& section : config.distributedWorkloads.local.userGroupProfiles.sections) {
         EXPECT_TRUE(section.validationErrors.empty());
      }
      for (const auto& section : config.distributedWorkloads.local.resourceProfiles.sections) {
         EXPECT_TRUE(section.validationErrors.empty());
      }
      for (const auto& section : config.distributedWorkloads.slurm.userGroupProfiles.sections) {
         EXPECT_TRUE(section.validationErrors.empty());
      }
      for (const auto& section : config.distributedWorkloads.slurm.resourceProfiles.sections) {
         EXPECT_TRUE(section.validationErrors.empty());
      }
      for (const auto& section : config.distributedWorkloads.kubernetes.userGroupProfiles.sections) {
         EXPECT_TRUE(section.validationErrors.empty());
      }
      for (const auto& section : config.distributedWorkloads.kubernetes.resourceProfiles.sections) {
         EXPECT_TRUE(section.validationErrors.empty());
      }
      for (const auto& section : config.workbench.oauthIntegrations.databricksIntegration.sections) {
         EXPECT_TRUE(section.validationErrors.empty());
      }
      for (const auto& section : config.workbench.oauthIntegrations.snowflakeIntegrations.sections) {
         EXPECT_TRUE(section.validationErrors.empty());
      }
      for (const auto& section : config.workbench.oauthIntegrations.customOauth.sections) {
         EXPECT_TRUE(section.validationErrors.empty());
      }
}

} // namespace tests
} // namespace admin_ui
} // namespace server
} // namespace rstudio
