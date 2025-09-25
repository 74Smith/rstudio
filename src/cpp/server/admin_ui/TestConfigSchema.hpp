/**
 * TestConfigSchema.hpp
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

#ifndef TEST_CONFIG_SCHEMA_HPP
#define TEST_CONFIG_SCHEMA_HPP

#include <string>

namespace rstudio {
namespace server {
namespace admin_ui {
namespace tests {

// Full JSON with values in each field for testing
const std::string FULL_CONFIG_SCHEMA_JSON = R"({
  "key": "root",
  "sections": [
    {
      "key": "distributedWorkloads",
      "sections": [
        {
          "key": "local",
          "sections": [
            {
              "key": "userGroupProfiles",
              "sections": [
                {
                  "key": "local-userGroupProfiles-1",
                  "fields": [
                    {"key": "allow-custom-resources", "value": true},
                    {"key": "default-cpus", "value": 1},
                    {"key": "default-mem-mb", "value": 2},
                    {"key": "max-cpus", "value": 3},
                    {"key": "max-mem-mb", "value": 4},
                    {"key": "resource-profiles", "value": ["local-resourceProfiles-1"]}
                  ]
                },
                {
                  "key": "local-userGroupProfiles-2",
                  "fields": [
                    {"key": "allow-custom-resources", "value": false},
                    {"key": "default-cpus", "value": 5},
                    {"key": "default-mem-mb", "value": 6},
                    {"key": "max-cpus", "value": 7},
                    {"key": "max-mem-mb", "value": 8},
                    {"key": "resource-profiles", "value": ["local-resourceProfiles-2"]}
                  ]
                }
              ]
            },
            {
              "key": "resourceProfiles",
              "sections": [
                {
                  "key": "local-resourceProfiles-1",
                  "fields": [
                    {"key": "name", "value": "local-resourceProfiles-1-name"},
                    {"key": "cpus", "value": 9},
                    {"key": "mem-mb", "value": 10}
                  ]
                },
                {
                  "key": "local-resourceProfiles-2",
                  "fields": [
                    {"key": "name", "value": "local-resourceProfiles-2-name"},
                    {"key": "cpus", "value": 11},
                    {"key": "mem-mb", "value": 12}
                  ]
                }
              ]
            }
          ]
        },
        {
          "key": "slurm",
          "sections": [
            {
              "key": "userGroupProfiles",
              "sections": [
                {
                  "key": "slurm-userGroupProfiles-1",
                  "fields": [
                    {"key": "allow-custom-resources", "value": true},
                    {"key": "default-cpus", "value": 13},
                    {"key": "default-mem-mb", "value": 14},
                    {"key": "max-cpus", "value": 15},
                    {"key": "max-mem-mb", "value": 16},
                    {"key": "default-gpus", "value": 17},
                    {"key": "max-gpus", "value": 18},
                    {"key": "allowed-partitions", "value": ["partition-1", "partition-2"]},
                    {"key": "default-partition", "value": "partition-1"},
                    {"key": "resource-profiles", "value": ["slurm-resourceProfiles-1"]},
                    {"key": "singularity-image-directory", "value": "/opt/singularity/images"},
                    {"key": "default-singularity-image", "value": "slurm-default.simg"}
                  ]
                }
              ]
            },
            {
              "key": "resourceProfiles",
              "sections": [
                {
                  "key": "slurm-resourceProfiles-1",
                  "fields": [
                    {"key": "name", "value": "slurm-resourceProfiles-1-name"},
                    {"key": "cpus", "value": 19},
                    {"key": "mem-mb", "value": 20},
                    {"key": "gpus", "value": 21},
                    {"key": "partition", "value": "partition-1"}
                  ]
                }
              ]
            }
          ]
        },
        {
          "key": "kubernetes",
          "sections": [
            {
              "key": "userGroupProfiles",
              "sections": [
                {
                  "key": "kubernetes-userGroupProfiles-1",
                  "fields": [
                    {"key": "allow-custom-resources", "value": false},
                    {"key": "default-cpus", "value": 22},
                    {"key": "max-cpus", "value": 23},
                    {"key": "max-cpus-request", "value": 24},
                    {"key": "cpu-request-ratio", "value": 0.5},
                    {"key": "default-mem-mb", "value": 25},
                    {"key": "default-mem-mb-request", "value": 26},
                    {"key": "max-mem-mb", "value": 27},
                    {"key": "max-mem-mb-request", "value": 28},
                    {"key": "memory-request-ratio", "value": 0.75},
                    {"key": "default-nvidia-gpus", "value": 29},
                    {"key": "max-nvidia-gpus", "value": 30},
                    {"key": "default-amd-gpus", "value": 31},
                    {"key": "max-amd-gpus", "value": 32},
                    {"key": "container-images", "value": ["kube-image-1", "kube-image-2"]},
                    {"key": "default-container-image", "value": "kube-image-1"},
                    {"key": "allow-unknown-images", "value": false}
                  ]
                }
              ]
            },
            {
              "key": "resourceProfiles",
              "sections": [
                {
                  "key": "kubernetes-resourceProfiles-1",
                  "fields": [
                    {"key": "name", "value": "kubernetes-resourceProfiles-1-name"},
                    {"key": "cpus", "value": 33},
                    {"key": "mem-mb", "value": 34},
                    {"key": "gpus", "value": 35},
                    {"key": "partition", "value": "kube-partition-1"},
                    {"key": "nvidia-gpus", "value": 36},
                    {"key": "amd-gpus", "value": 37}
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
                {"key": "provider", "value": "sqlite-provider-1"},
                {"key": "directory", "value": "/var/lib/rstudio-server/db1"},
                {"key": "host", "value": "db1-host"},
                {"key": "port", "value": 38},
                {"key": "username", "value": "db1-user"},
                {"key": "password", "value": "db1-password"},
                {"key": "connection-uri", "value": "db1-uri"}
              ]
            },
            {
              "key": "auditDatabase",
              "fields": [
                {"key": "provider", "value": "audit-provider-2"},
                {"key": "directory", "value": "/var/lib/rstudio-server/db2"},
                {"key": "host", "value": "db2-host"},
                {"key": "port", "value": 39},
                {"key": "username", "value": "db2-user"},
                {"key": "password", "value": "db2-password"},
                {"key": "connection-uri", "value": "db2-uri"}
              ]
            }
          ]
        },
        {
          "key": "oauthIntegrations",
          "sections": [
            {
              "key": "databricksIntegration",
              "sections": [
                {
                  "key": "databricksIntegration-1",
                  "fields": [
                    {"key": "name", "value": "databricks-name-1"},
                    {"key": "url", "value": "https://databricks-1"},
                    {"key": "client-id", "value": "databricks-client-id-1"},
                    {"key": "client-secret", "value": "databricks-client-secret-1"}
                  ]
                }
              ]
            },
            {
              "key": "snowflakeIntegrations",
              "sections": [
                {
                  "key": "snowflakeIntegrations-1",
                  "fields": [
                    {"key": "name", "value": "snowflake-name-1"},
                    {"key": "account", "value": "snowflake-account-1"},
                    {"key": "client-id", "value": "snowflake-client-id-1"},
                    {"key": "client-secret", "value": "snowflake-client-secret-1"}
                  ]
                }
              ]
            },
            {
              "key": "customOauth",
              "sections": [
                {
                  "key": "customOauth-1",
                  "fields": [
                    {"key": "name", "value": "custom-oauth-name-1"},
                    {"key": "client-id", "value": "custom-oauth-client-id-1"},
                    {"key": "client-secret", "value": "custom-oauth-client-secret-1"},
                    {"key": "authorize-url", "value": "https://custom-oauth-authorize-1"},
                    {"key": "token-url", "value": "https://custom-oauth-token-1"},
                    {"key": "scopes", "value": ["scope-1", "scope-2"]}
                  ]
                }
              ]
            }
          ]
        }
      ]
    }
  ]
})";

} // namespace tests
} // namespace admin_ui
} // namespace server  
} // namespace rstudio

#endif // TEST_CONFIG_SCHEMA_HPP