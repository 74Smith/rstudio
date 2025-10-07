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
#include <tests/TestThat.hpp>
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

TEST_CASE("ConfigValues")
{
   SECTION("Config values match values in a full JSON schema")
   {
      Config config;
      Error error = config.parseFromJson(FULL_CONFIG_SCHEMA_JSON);
      REQUIRE_FALSE(error);

      // Verify root config
      CHECK(config.key == "root");

      // Verify DistributedWorkloads section
      CHECK(config.distributedWorkloads.key == "distributedWorkloads");

      // Verify Local workloads
      CHECK(config.distributedWorkloads.local.key == "local");

      // Verify Local User Group Profiles
      CHECK(config.distributedWorkloads.local.userGroupProfiles.key == "userGroupProfiles");
      REQUIRE(config.distributedWorkloads.local.userGroupProfiles.sections.size() == 2);

      // Check first local user group profile
      auto& localProfile1 = config.distributedWorkloads.local.userGroupProfiles.sections[0];
      CHECK(localProfile1.key == "local-userGroupProfiles-1");
      CHECK(localProfile1.allowCustomResources == true);
      CHECK(localProfile1.defaultCpus == 1);
      CHECK(localProfile1.defaultMemMb == 2);
      CHECK(localProfile1.maxCpus == 3);
      CHECK(localProfile1.maxMemMb == 4);
      REQUIRE(localProfile1.resourceProfiles.size() == 1);
      CHECK(localProfile1.resourceProfiles[0] == "local-resourceProfiles-1");

      // Check second local user group profile
      auto& localProfile2 = config.distributedWorkloads.local.userGroupProfiles.sections[1];
      CHECK(localProfile2.key == "local-userGroupProfiles-2");
      CHECK(localProfile2.allowCustomResources == false);
      CHECK(localProfile2.defaultCpus == 5);
      CHECK(localProfile2.defaultMemMb == 6);
      CHECK(localProfile2.maxCpus == 7);
      CHECK(localProfile2.maxMemMb == 8);
      REQUIRE(localProfile2.resourceProfiles.size() == 1);
      CHECK(localProfile2.resourceProfiles[0] == "local-resourceProfiles-2");

      // Verify Local Resource Profiles
      CHECK(config.distributedWorkloads.local.resourceProfiles.key == "resourceProfiles");
      REQUIRE(config.distributedWorkloads.local.resourceProfiles.sections.size() == 2);

      // Check first local resource profile
      auto& localResource1 = config.distributedWorkloads.local.resourceProfiles.sections[0];
      CHECK(localResource1.key == "local-resourceProfiles-1");
      CHECK(localResource1.name == "local-resourceProfiles-1-name");
      CHECK(localResource1.cpus == 9);
      CHECK(localResource1.memMb == 10);

      // Check second local resource profile
      auto& localResource2 = config.distributedWorkloads.local.resourceProfiles.sections[1];
      CHECK(localResource2.key == "local-resourceProfiles-2");
      CHECK(localResource2.name == "local-resourceProfiles-2-name");
      CHECK(localResource2.cpus == 11);
      CHECK(localResource2.memMb == 12);

      // Verify SLURM workloads
      CHECK(config.distributedWorkloads.slurm.key == "slurm");

      // Verify SLURM User Group Profiles
      CHECK(config.distributedWorkloads.slurm.userGroupProfiles.key == "userGroupProfiles");
      REQUIRE(config.distributedWorkloads.slurm.userGroupProfiles.sections.size() == 1);

      // Check SLURM user group profile
      auto& slurmProfile1 = config.distributedWorkloads.slurm.userGroupProfiles.sections[0];
      CHECK(slurmProfile1.key == "slurm-userGroupProfiles-1");
      CHECK(slurmProfile1.allowCustomResources == true);
      CHECK(slurmProfile1.defaultCpus == 13);
      CHECK(slurmProfile1.defaultMemMb == 14);
      CHECK(slurmProfile1.maxCpus == 15);
      CHECK(slurmProfile1.maxMemMb == 16);
      CHECK(slurmProfile1.defaultGpus == 17);
      CHECK(slurmProfile1.maxGpus == 18);
      REQUIRE(slurmProfile1.allowedPartitions.size() == 2);
      CHECK(slurmProfile1.allowedPartitions[0] == "partition-1");
      CHECK(slurmProfile1.allowedPartitions[1] == "partition-2");
      CHECK(slurmProfile1.defaultPartition == "partition-1");
      REQUIRE(slurmProfile1.resourceProfiles.size() == 1);
      CHECK(slurmProfile1.resourceProfiles[0] == "slurm-resourceProfiles-1");
      CHECK(slurmProfile1.singularityImageDirectory == "/opt/singularity/images");
      CHECK(slurmProfile1.defaultSingularityImage == "slurm-default.simg");

      // Verify SLURM Resource Profiles
      CHECK(config.distributedWorkloads.slurm.resourceProfiles.key == "resourceProfiles");
      REQUIRE(config.distributedWorkloads.slurm.resourceProfiles.sections.size() == 1);

      // Check SLURM resource profile
      auto& slurmResource1 = config.distributedWorkloads.slurm.resourceProfiles.sections[0];
      CHECK(slurmResource1.key == "slurm-resourceProfiles-1");
      CHECK(slurmResource1.name == "slurm-resourceProfiles-1-name");
      CHECK(slurmResource1.cpus == 19);
      CHECK(slurmResource1.memMb == 20);
      CHECK(slurmResource1.gpus == 21);
      CHECK(slurmResource1.partition == "partition-1");

      // Verify Kubernetes workloads
      CHECK(config.distributedWorkloads.kubernetes.key == "kubernetes");

      // Verify Kubernetes User Group Profiles
      CHECK(config.distributedWorkloads.kubernetes.userGroupProfiles.key == "userGroupProfiles");
      REQUIRE(config.distributedWorkloads.kubernetes.userGroupProfiles.sections.size() == 1);

      // Check Kubernetes user group profile
      auto& kubeProfile1 = config.distributedWorkloads.kubernetes.userGroupProfiles.sections[0];
      CHECK(kubeProfile1.key == "kubernetes-userGroupProfiles-1");
      CHECK(kubeProfile1.allowCustomResources == false);
      CHECK(kubeProfile1.defaultCpus == 22);
      CHECK(kubeProfile1.maxCpus == 23);
      CHECK(kubeProfile1.maxCpusRequest == 24);
      CHECK(kubeProfile1.cpuRequestRatio == 0.5f);
      CHECK(kubeProfile1.defaultMemMb == 25);
      CHECK(kubeProfile1.defaultMemMbRequest == 26);
      CHECK(kubeProfile1.maxMemMb == 27);
      CHECK(kubeProfile1.maxMemMbRequest == 28);
      CHECK(kubeProfile1.memoryRequestRatio == 0.75f);
      CHECK(kubeProfile1.defaultNvidiaGpus == 29);
      CHECK(kubeProfile1.maxNvidiaGpus == 30);
      CHECK(kubeProfile1.defaultAmdGpus == 31);
      CHECK(kubeProfile1.maxAmdGpus == 32);
      REQUIRE(kubeProfile1.containerImages.size() == 2);
      CHECK(kubeProfile1.containerImages[0] == "kube-image-1");
      CHECK(kubeProfile1.containerImages[1] == "kube-image-2");
      CHECK(kubeProfile1.defaultContainerImage == "kube-image-1");
      CHECK(kubeProfile1.allowUnknownImages == false);

      // Verify Kubernetes Resource Profiles
      CHECK(config.distributedWorkloads.kubernetes.resourceProfiles.key == "resourceProfiles");
      REQUIRE(config.distributedWorkloads.kubernetes.resourceProfiles.sections.size() == 1);

      // Check Kubernetes resource profile
      auto& kubeResource1 = config.distributedWorkloads.kubernetes.resourceProfiles.sections[0];
      CHECK(kubeResource1.key == "kubernetes-resourceProfiles-1");
      CHECK(kubeResource1.name == "kubernetes-resourceProfiles-1-name");
      CHECK(kubeResource1.cpus == 33);
      CHECK(kubeResource1.memMb == 34);
      CHECK(kubeResource1.nvidiaGpus == 36);
      CHECK(kubeResource1.amdGpus == 37);

      // Verify Workbench section
      CHECK(config.workbench.key == "workbench");

      // Verify Database section
      CHECK(config.workbench.database.key == "database");

      // Verify Internal Database
      CHECK(config.workbench.database.internalDatabase.key == "internalDatabase");
      CHECK(config.workbench.database.internalDatabase.provider == "sqlite-provider-1");
      CHECK(config.workbench.database.internalDatabase.directory == "/var/lib/rstudio-server/db1");
      CHECK(config.workbench.database.internalDatabase.host == "db1-host");
      CHECK(config.workbench.database.internalDatabase.port == 38);
      CHECK(config.workbench.database.internalDatabase.username == "db1-user");
      CHECK(config.workbench.database.internalDatabase.password == "db1-password"); // pragma: allowlist secret
      CHECK(config.workbench.database.internalDatabase.connectionUri == "db1-uri");

      // Verify Audit Database
      CHECK(config.workbench.database.auditDatabase.key == "auditDatabase");
      CHECK(config.workbench.database.auditDatabase.provider == "audit-provider-2");
      CHECK(config.workbench.database.auditDatabase.directory == "/var/lib/rstudio-server/db2");
      CHECK(config.workbench.database.auditDatabase.host == "db2-host");
      CHECK(config.workbench.database.auditDatabase.port == 39);
      CHECK(config.workbench.database.auditDatabase.username == "db2-user");
      CHECK(config.workbench.database.auditDatabase.password == "db2-password"); // pragma: allowlist secret
      CHECK(config.workbench.database.auditDatabase.connectionUri == "db2-uri");

      // Verify OAuth Integrations
      CHECK(config.workbench.oauthIntegrations.key == "oauthIntegrations");

      // Verify Databricks Integration
      CHECK(config.workbench.oauthIntegrations.databricksIntegration.key == "databricksIntegration");
      REQUIRE(config.workbench.oauthIntegrations.databricksIntegration.sections.size() == 1);

      auto& databricksInteg1 = config.workbench.oauthIntegrations.databricksIntegration.sections[0];
      CHECK(databricksInteg1.key == "databricksIntegration-1");
      CHECK(databricksInteg1.name == "databricks-name-1");
      CHECK(databricksInteg1.url == "https://databricks-1");
      CHECK(databricksInteg1.clientId == "databricks-client-id-1");
      CHECK(databricksInteg1.clientSecret == "databricks-client-secret-1"); // pragma: allowlist secret

      // Verify Snowflake OAuth Integrations
      CHECK(config.workbench.oauthIntegrations.snowflakeIntegrations.key == "snowflakeIntegrations");
      REQUIRE(config.workbench.oauthIntegrations.snowflakeIntegrations.sections.size() == 1);

      auto& snowflakeInteg1 = config.workbench.oauthIntegrations.snowflakeIntegrations.sections[0];
      CHECK(snowflakeInteg1.key == "snowflakeIntegrations-1");
      CHECK(snowflakeInteg1.name == "snowflake-name-1");
      CHECK(snowflakeInteg1.account == "snowflake-account-1");
      CHECK(snowflakeInteg1.clientId == "snowflake-client-id-1");
      CHECK(snowflakeInteg1.clientSecret == "snowflake-client-secret-1"); // pragma: allowlist secret

      // Verify Custom OAuth
      CHECK(config.workbench.oauthIntegrations.customOauth.key == "customOauth");
      REQUIRE(config.workbench.oauthIntegrations.customOauth.sections.size() == 1);

      auto& customOauth1 = config.workbench.oauthIntegrations.customOauth.sections[0];
      CHECK(customOauth1.key == "customOauth-1");
      CHECK(customOauth1.name == "custom-oauth-name-1");
      CHECK(customOauth1.clientId == "custom-oauth-client-id-1");
      CHECK(customOauth1.clientSecret == "custom-oauth-client-secret-1"); // pragma: allowlist secret
      CHECK(customOauth1.authorizeUrl == "https://custom-oauth-authorize-1");
      CHECK(customOauth1.tokenUrl == "https://custom-oauth-token-1");
      REQUIRE(customOauth1.scopes.size() == 2);
      CHECK(customOauth1.scopes[0] == "scope-1");
      CHECK(customOauth1.scopes[1] == "scope-2");

      // Verify no validation errors occurred
      CHECK(config.validationErrors.empty());
      CHECK(config.distributedWorkloads.validationErrors.empty());
      CHECK(config.distributedWorkloads.local.validationErrors.empty());
      CHECK(config.distributedWorkloads.local.userGroupProfiles.validationErrors.empty());
      CHECK(config.distributedWorkloads.local.resourceProfiles.validationErrors.empty());
      CHECK(config.distributedWorkloads.slurm.validationErrors.empty());
      CHECK(config.distributedWorkloads.slurm.userGroupProfiles.validationErrors.empty());
      CHECK(config.distributedWorkloads.slurm.resourceProfiles.validationErrors.empty());
      CHECK(config.distributedWorkloads.kubernetes.validationErrors.empty());
      CHECK(config.distributedWorkloads.kubernetes.userGroupProfiles.validationErrors.empty());
      CHECK(config.distributedWorkloads.kubernetes.resourceProfiles.validationErrors.empty());
      CHECK(config.workbench.validationErrors.empty());
      CHECK(config.workbench.database.validationErrors.empty());
      CHECK(config.workbench.database.internalDatabase.validationErrors.empty());
      CHECK(config.workbench.database.auditDatabase.validationErrors.empty());
      CHECK(config.workbench.oauthIntegrations.validationErrors.empty());
      CHECK(config.workbench.oauthIntegrations.databricksIntegration.validationErrors.empty());
      CHECK(config.workbench.oauthIntegrations.snowflakeIntegrations.validationErrors.empty());
      CHECK(config.workbench.oauthIntegrations.customOauth.validationErrors.empty());

      // Verify individual section validation errors are empty
      for (const auto& section : config.distributedWorkloads.local.userGroupProfiles.sections) {
         CHECK(section.validationErrors.empty());
      }
      for (const auto& section : config.distributedWorkloads.local.resourceProfiles.sections) {
         CHECK(section.validationErrors.empty());
      }
      for (const auto& section : config.distributedWorkloads.slurm.userGroupProfiles.sections) {
         CHECK(section.validationErrors.empty());
      }
      for (const auto& section : config.distributedWorkloads.slurm.resourceProfiles.sections) {
         CHECK(section.validationErrors.empty());
      }
      for (const auto& section : config.distributedWorkloads.kubernetes.userGroupProfiles.sections) {
         CHECK(section.validationErrors.empty());
      }
      for (const auto& section : config.distributedWorkloads.kubernetes.resourceProfiles.sections) {
         CHECK(section.validationErrors.empty());
      }
      for (const auto& section : config.workbench.oauthIntegrations.databricksIntegration.sections) {
         CHECK(section.validationErrors.empty());
      }
      for (const auto& section : config.workbench.oauthIntegrations.snowflakeIntegrations.sections) {
         CHECK(section.validationErrors.empty());
      }
      for (const auto& section : config.workbench.oauthIntegrations.customOauth.sections) {
         CHECK(section.validationErrors.empty());
      }
   }
}

} // namespace tests
} // namespace admin_ui
} // namespace server
} // namespace rstudio