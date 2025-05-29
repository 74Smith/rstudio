import { delay, http, HttpHandler, HttpResponse } from "msw"

export const MOCK_MODEL = {
  username: "brice",
  systemUsername: "brice",
  shared_projects: [],
  projects: [
    {
      name: "example",
      path: "~/example",
      display_name: "",
      id: "5a7763c215e55",
      canonical_path: "~/example",
      not_found: false,
      last_used: 1746713147000.0,
      owner: "Me"
    }
  ],
  notebooks: [],
  launcher_sessions: true,
  jobs: [],
  jobs_error: null,
  version: "2025.08.0-daily+81.pro5",
  commit: "96151a17d95fa8a1d79fd3042b7c03bcfdfe40fe", // pragma: allowlist secret
  build: "2042",
  release_name: "Sandyland Bluebonnet",
  copyright_year: "2025",
  debug_build: false,
  empty_project_id: "cfc78a31",
  workspaces_project_id: "3c286bd3",
  workbenches: ["RStudio", "JupyterLab", "VS Code", "Positron"],
  workbench_session_timeout_kill_hours: { "VS Code": 0.0, Positron: 0.0 },
  sessions: [
    {
      url: "http://localhost:8787/s/5a7763c215e55a12d4731/",
      id: "a12d4731",
      launch_parameters: {
        cluster: "Local",
        container_image: "",
        default_image: "",
        container_images: [],
        placement_constraints: [],
        queues: [],
        name: "example1",
        resource_limits: [],
        resource_profile: ""
      },
      created: 1746563295559.0,
      activity_state: "finished",
      last_state_updated: 1746716306681.0,
      label: "example1",
      display_name: "example1",
      status_detail: "",
      project: "5a7763c215e55",
      project_id: "3c215e55",
      running: true,
      working_dir: "/home/brice/example",
      executing: false,
      save_prompt_required: true,
      last_used: 1746713155349.0,
      r_version: "4.4.3",
      r_version_label: "",
      r_version_home: "/opt/R/4.4.3/lib/R",
      suspend_size: 0,
      workbench: "RStudio"
    },
    {
      url: "http://localhost:8787/s/5a776cfc78a316b97d22b/",
      id: "6b97d22b",
      launch_parameters: {
        cluster: "Local",
        container_image: "",
        default_image: "",
        container_images: [],
        placement_constraints: [],
        queues: [],
        name: "RStudio Pro Session 2",
        resource_limits: [],
        snowflake_account: "duloftf-posit-software-pbc-dev",
        snowflake_role: "DEVELOPER",
        resource_profile: ""
      },
      created: 1746819951668.0,
      activity_state: "suspended",
      last_state_updated: 1747339755141.0,
      label: "RStudio Pro Session 2",
      display_name: "RStudio Pro Session 2",
      status_detail: "",
      project: null,
      project_id: "none",
      running: false,
      working_dir: "~",
      executing: false,
      save_prompt_required: true,
      last_used: 1747339711239.0,
      r_version: "4.4.3",
      r_version_label: "",
      r_version_home: "/opt/R/4.4.3/lib/R",
      suspend_size: 3048964,
      workbench: "RStudio"
    },
    {
      url: "http://localhost:8787/s/5a776cfc78a3176d6ea2a/",
      id: "76d6ea2a",
      launch_parameters: {
        cluster: "Local",
        container_image: "",
        default_image: "",
        container_images: [],
        placement_constraints: [],
        queues: [],
        name: "RStudio Pro Session 2",
        resource_limits: [],
        snowflake_account: "duloftf-posit-software-pbc-dev",
        snowflake_role: "DEVELOPER",
        resource_profile: ""
      },
      created: 1746818466132.0,
      activity_state: "suspended",
      last_state_updated: 1747079007248.0,
      label: "This is a new session",
      display_name: "This is a new session",
      status_detail: "",
      project: null,
      project_id: "none",
      running: false,
      working_dir: "~",
      executing: false,
      save_prompt_required: false,
      last_used: 1746830686041.0,
      r_version: "4.4.3",
      r_version_label: "",
      r_version_home: "/opt/R/4.4.3/lib/R",
      suspend_size: 1611169,
      workbench: "RStudio"
    },
    {
      url: "http://localhost:8787/s/5a7763c215e551239a1b8/",
      id: "1239a1b8",
      launch_parameters: {
        cluster: "Local",
        container_image: "",
        default_image: "",
        container_images: [],
        placement_constraints: [],
        queues: [],
        name: "RStudio Pro Session",
        resource_limits: [],
        snowflake_account: "duloftf-posit-software-pbc-dev",
        snowflake_role: "DEVELOPER",
        resource_profile: ""
      },
      created: 1746563156896.0,
      activity_state: "suspended",
      last_state_updated: 1747079007249.0,
      label: "RStudio Pro Session",
      display_name: "RStudio Pro Session",
      status_detail: "",
      project: "5a7763c215e55",
      project_id: "3c215e55",
      running: false,
      working_dir: "/home/brice/example",
      executing: false,
      save_prompt_required: true,
      last_used: 1746825696406.0,
      r_version: "4.4.3",
      r_version_label: "",
      r_version_home: "/opt/R/4.4.3/lib/R",
      suspend_size: 3051577,
      workbench: "RStudio"
    },
    {
      url: "http://localhost:8787/s/5a7766ae9dc1bcea7c5b8/",
      id: "cea7c5b8",
      launch_parameters: {
        cluster: "Local",
        container_image: "",
        default_image: "",
        container_images: [],
        placement_constraints: [],
        queues: [],
        name: "Positron Pro Session",
        resource_limits: [],
        resource_profile: ""
      },
      created: 1746547939696.0,
      activity_state: "finished",
      last_state_updated: 1746716306682.0,
      label: "Positron Pro Session",
      display_name: "Positron Pro Session",
      status_detail: "",
      running: false,
      working_dir: "",
      workbench: "Positron"
    },
    {
      url: "http://localhost:8787/s/5a7763c9ab5a7f633326d/",
      id: "f633326d",
      launch_parameters: {
        cluster: "Local",
        container_image: "",
        default_image: "",
        container_images: [],
        placement_constraints: [],
        queues: [],
        name: "VS Code Session",
        resource_limits: [],
        resource_profile: ""
      },
      created: 1746547635555.0,
      activity_state: "finished",
      last_state_updated: 1746716306682.0,
      label: "VS Code Session",
      display_name: "VS Code Session",
      status_detail: "",
      running: false,
      working_dir: "",
      workbench: "VS Code"
    }
  ],
  remaining_sessions: 2147483647,
  new_session_url: "http://localhost:8787/s/57ea13c286bd33c286bd3/workspaces/new_session",
  new_project_url: "http://localhost:8787/s/57ea13c286bd33c286bd3/workspaces/new_session?action=new_project",
  open_project_url: "http://localhost:8787/s/57ea13c286bd33c286bd3/workspaces/new_session?action=open_project",
  recently_published: [],
  timestamp: 1747684347915.0
}

export const handlers: HttpHandler[] = [
  http.post("/aws_roles", () =>
    HttpResponse.json({
      result: true
    })
  ),
  http.post("/databricks_instances", () =>
    HttpResponse.json({
      result: true,
      instances: [
        {
          name: "main",
          url: "https://rstudio-partner-posit-default.cloud.databricks.com",
          client_id: "b043a0b6",
          scopes: ["all-apis", "offline_access"],
          auth_url: "https://rstudio-partner-posit-default.cloud.databricks.com/oidc/v1/authorize",
          token_url: "https://rstudio-partner-posit-default.cloud.databricks.com/oidc/v1/token",
          authenticated: true
        },
        {
          name: "aws",
          display_name: "Example",
          url: "https://my-databricks-instance.com",
          client_id: "45e11c54",
          scopes: ["all-apis", "offline_access"],
          auth_url: "https://my-databricks-instance.com/oidc/v1/authorize",
          token_url: "https://my-databricks-instance.com/oidc/v1/token",
          authenticated: false
        }
      ]
    })
  ),
  http.post("/snowflake_accounts", () =>
    HttpResponse.json({
      result: true,
      accounts: [
        {
          account_id: "duloftf-posit-software-pbc-dev",
          client_id: "NKMV",
          issuer: "https://duloftf-posit-software-pbc-dev.snowflakecomputing.com/oauth",
          auth_url: "https://duloftf-posit-software-pbc-dev.snowflakecomputing.com/oauth/authorize",
          token_url: "https://duloftf-posit-software-pbc-dev.snowflakecomputing.com/oauth/token-request",
          display_name: "POSIT_SOFTWARE_PBC_DEV"
        },
        {
          account_id: "duloftf-posit-software-pbc",
          client_id: "3bot9",
          issuer: "https://duloftf-posit-software-pbc.snowflakecomputing.com/oauth",
          auth_url: "https://duloftf-posit-software-pbc.snowflakecomputing.com/oauth/authorize",
          token_url: "https://duloftf-posit-software-pbc.snowflakecomputing.com/oauth/token-request",
          display_name: "POSIT_SOFTWARE_PBC"
        }
      ]
    })
  ),
  http.post("/snowflake_roles", () =>
    HttpResponse.json({
      result: true,
      roles: [
        {
          account_id: "duloftf-posit-software-pbc-dev",
          authenticated: false,
          name: '"APP GROUP - SNOWFLAKE-DEV - DEVELOPER"'
        },
        {
          account_id: "duloftf-posit-software-pbc-dev",
          authenticated: false,
          name: '"TEST_ROLE SPACE"'
        },
        {
          account_id: "duloftf-posit-software-pbc-dev",
          authenticated: false,
          name: '"TEST_ROLE.PERIOD"'
        },
        {
          account_id: "duloftf-posit-software-pbc-dev",
          authenticated: false,
          name: "\"TEST_ROLE_'QUOTE'\""
        },
        {
          account_id: "duloftf-posit-software-pbc-dev",
          authenticated: false,
          name: '"TEST_ROLE_(╯°□°）╯︵ ┻━┻"'
        },
        {
          account_id: "duloftf-posit-software-pbc-dev",
          authenticated: false,
          name: '"TEST_ROLE_https://domain.tld?param=1&test=encoded%20value"'
        },
        {
          account_id: "duloftf-posit-software-pbc-dev",
          authenticated: false,
          name: '"TEST_ROLE_lowercase"'
        },
        {
          account_id: "duloftf-posit-software-pbc-dev",
          authenticated: true,
          name: "DEVELOPER"
        },
        {
          account_id: "duloftf-posit-software-pbc-dev",
          authenticated: false,
          name: "NATIVE_APP_ADMIN"
        },
        {
          account_id: "duloftf-posit-software-pbc-dev",
          authenticated: false,
          name: "NATIVE_APP_USER"
        },
        {
          account_id: "duloftf-posit-software-pbc-dev",
          authenticated: false,
          name: "PUBLIC"
        },
        {
          account_id: "duloftf-posit-software-pbc-dev",
          authenticated: false,
          name: "TEST_ROLE_1"
        },
        {
          account_id: "duloftf-posit-software-pbc-dev",
          authenticated: false,
          name: "TEST_ROLE_2"
        },
        {
          account_id: "duloftf-posit-software-pbc-dev",
          authenticated: false,
          name: "TEST_ROLE_3"
        },
        {
          account_id: "duloftf-posit-software-pbc-dev",
          authenticated: false,
          name: "TUTORIAL"
        }
      ],
      refresh_allowed: true
    })
  ),
  http.post("api/add_app_role", () =>
    HttpResponse.json({
      result: true
    })
  ),
  http.post("update_session_launch_params", () =>
    HttpResponse.json({
      result: true
    })
  ),
  http.post("get_info", () =>
    HttpResponse.json({
      result: true,
      clusters: [
        {
          supportsContainers: false,
          queues: [],
          config: [
            {
              name: "pamProfile",
              valueType: "string"
            },
            {
              name: "encryptedPassword",
              valueType: "string"
            },
            {
              name: "initializationVector",
              valueType: "string"
            }
          ],
          resourceLimits: [],
          placementConstraints: [],
          resourceProfiles: [],
          name: "Local",
          type: "Local",
          workbenches: {
            RStudio: {
              supports_interactive_sessions: true,
              supports_adhoc_jobs: true
            },
            JupyterLab: {
              supports_interactive_sessions: true,
              supports_adhoc_jobs: true
            },
            "Jupyter Notebook": {
              supports_interactive_sessions: true,
              supports_adhoc_jobs: true
            },
            "VS Code": {
              supports_interactive_sessions: true,
              supports_adhoc_jobs: true
            },
            Positron: {
              supports_interactive_sessions: true,
              supports_adhoc_jobs: true
            }
          },
          images: []
        },
        {
          supportsContainers: true,
          config: [
            {
              name: "secret",
              valueType: "string"
            },
            {
              name: "serviceAccountName",
              valueType: "enum",
              value: "default,rstudio-launcher-rbac"
            }
          ],
          resourceLimits: [
            {
              type: "cpuCount"
            },
            {
              type: "CPU Request"
            },
            {
              type: "memory"
            },
            {
              type: "Memory Request"
            }
          ],
          placementConstraints: [],
          resourceProfiles: [
            {
              name: "default",
              displayName: "Default",
              limits: [
                {
                  type: "cpuCount",
                  value: "1"
                },
                {
                  type: "memory",
                  value: "4096"
                },
                {
                  type: "AMD GPUs",
                  value: "0"
                },
                {
                  type: "NVIDIA GPUs",
                  value: "0"
                }
              ]
            },
            {
              name: "small",
              displayName: "small",
              limits: [
                {
                  type: "cpuCount",
                  value: "1"
                },
                {
                  type: "memory",
                  value: "512"
                },
                {
                  type: "AMD GPUs",
                  value: "0"
                },
                {
                  type: "NVIDIA GPUs",
                  value: "0"
                }
              ]
            },
            {
              name: "default-gpu",
              displayName: "default-gpu",
              limits: [
                {
                  type: "cpuCount",
                  value: "1"
                },
                {
                  type: "memory",
                  value: "4096"
                },
                {
                  type: "AMD GPUs",
                  value: "0"
                },
                {
                  type: "NVIDIA GPUs",
                  value: "1"
                }
              ]
            },
            {
              name: "hugemem",
              displayName: "Huge Memory",
              limits: [
                {
                  type: "cpuCount",
                  value: "8"
                },
                {
                  type: "memory",
                  value: "262144"
                },
                {
                  type: "AMD GPUs",
                  value: "0"
                },
                {
                  type: "NVIDIA GPUs",
                  value: "0"
                }
              ]
            },
            {
              name: "custom",
              displayName: "Custom"
            }
          ],
          allowUnknownImages: true,
          containersUseHostNetwork: false,
          name: "Kubernetes",
          type: "Kubernetes",
          workbenches: {
            RStudio: {
              supports_interactive_sessions: true,
              supports_adhoc_jobs: true
            },
            JupyterLab: {
              supports_interactive_sessions: true,
              supports_adhoc_jobs: true
            },
            "Jupyter Notebook": {
              supports_interactive_sessions: true,
              supports_adhoc_jobs: true
            },
            "VS Code": {
              supports_interactive_sessions: true,
              supports_adhoc_jobs: true
            },
            Positron: {
              supports_interactive_sessions: true,
              supports_adhoc_jobs: true
            }
          },
          images: []
        },
        {
          supportsContainers: false,
          queues: ["main", "backup"],
          defaultQueue: "not-main",
          config: [],
          resourceLimits: [
            {
              type: "cpuCount",
              defaultValue: "1.000000",
              maxValue: "2.000000"
            },
            {
              type: "memory",
              defaultValue: "512.000000",
              maxValue: "1024.000000"
            }
          ],
          placementConstraints: [],
          resourceProfiles: [
            {
              name: "default",
              displayName: "Default",
              limits: [
                {
                  type: "cpuCount",
                  value: "1"
                },
                {
                  type: "memory",
                  value: "1024"
                }
              ]
            },
            {
              name: "small",
              displayName: "small",
              limits: [
                {
                  type: "cpuCount",
                  value: "1"
                },
                {
                  type: "memory",
                  value: "512"
                }
              ],
              queue: "backup"
            },
            {
              name: "default-gpu",
              displayName: "default-gpu",
              limits: [
                {
                  type: "cpuCount",
                  value: "1"
                },
                {
                  type: "memory",
                  value: "4096"
                }
              ]
            },
            {
              name: "hugemem",
              displayName: "Huge Memory",
              limits: [
                {
                  type: "cpuCount",
                  value: "8"
                },
                {
                  type: "memory",
                  value: "262144"
                }
              ]
            },
            {
              name: "custom",
              displayName: "Custom"
            }
          ],
          defaultImage: "default.simg",
          allowUnknownImages: true,
          containersUseHostNetwork: true,
          name: "Slurm",
          type: "Slurm",
          workbenches: {
            RStudio: {
              supports_interactive_sessions: true,
              supports_adhoc_jobs: true
            },
            JupyterLab: {
              supports_interactive_sessions: true,
              supports_adhoc_jobs: true
            },
            "Jupyter Notebook": {
              supports_interactive_sessions: true,
              supports_adhoc_jobs: true
            },
            "VS Code": {
              supports_interactive_sessions: true,
              supports_adhoc_jobs: true
            },
            Positron: {
              supports_interactive_sessions: true,
              supports_adhoc_jobs: true
            }
          },
          images: []
        }
      ],
      version: {
        major: 2,
        minor: 19,
        patch: 1,
        build: 3,
        revision: "2025-04-24T22:44:22Z.faedb79"
      },
      workbenches: {
        RStudio: {
          default_cluster: "Local",
          default_image: "rstudio/r-session-complete-preview:dev-jammy-daily",
          allow_insecure_context: true,
          lang: {
            name: "R",
            available: true
          }
        },
        JupyterLab: {
          default_cluster: "Local",
          default_image: "",
          allow_insecure_context: true,
          lang: {
            name: "Jupyter",
            available: true
          }
        },
        "Jupyter Notebook": {
          default_cluster: "Local",
          default_image: "",
          allow_insecure_context: true,
          lang: {
            name: "Jupyter",
            available: true
          }
        },
        "VS Code": {
          default_cluster: "Local",
          default_image: "vscode-image",
          lang: {
            name: "code-server",
            available: true
          },
          allow_insecure_context: false
        },
        Positron: {
          default_cluster: "Local",
          default_image: "",
          lang: {
            name: "Positron",
            available: true
          },
          allow_insecure_context: false
        }
      }
    })
  ),
  http.get("/model", async () => {
    console.log("Fetching model...")
    await delay(1_000)
    return HttpResponse.json(MOCK_MODEL)
  })
]
