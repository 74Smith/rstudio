import { delay, http, HttpHandler, HttpResponse } from "msw"
import type { SnowflakeRole } from "@/lib/api/launcher_types"
import { zodSchemaModel, type ZodDatabricksIntegration, type ZodSnowflakeIntegration } from "@/lib/api/schemas"

export const MOCK_API_MODEL = {
  username: "brice",
  systemUsername: "brice",
  shared_projects: [],
  projects: [
    {
      name: "simulation",
      path: "~/simulation",
      display_name: "",
      id: "d5de8dc5021d0",
      canonical_path: "~/simulation",
      not_found: false,
      last_used: 1749750837000.0,
      last_editor: "RStudio",
      editors: ["RStudio"],
      last_r_version: "4.5.0",
      created: 1750107459000.0,
      owner: "Me"
    }
  ],
  notebooks: [],
  launcher_sessions: true,
  jobs: [
    {
      id: "TG9jYWw6ZGJJeFRsTGY5NjVTVWJKUEdiOC00QT09", // pragma: allowlist secret
      cluster: "Local",
      name: "Session a12d4731(brice) - example1",
      user: "brice",
      queues: [],
      workingDirectory: "/home/brice",
      host: "amd",
      status: "Finished",
      exitCode: 0,
      command: "",
      exe: "",
      stdoutFile: "",
      stderrFile: "",
      stdin: "",
      args: [],
      environment: [],
      placementConstraints: [],
      lastUpdateTime: "2025-06-11T16:44:27.836827Z",
      submissionTime: "2025-06-11T16:43:46.356809Z",
      exposedPorts: [],
      mounts: [],
      config: [],
      resourceLimits: [],
      tags: [
        "d5de8cfc78a31a12d4731", // pragma: allowlist secret
        "d5de8cfc78a31", // pragma: allowlist secret
        "a12d4731",
        "rstudio-r-session",
        "rstudio-r-session-name:example1",
        "rstudio-r-session-id:a12d4731",
        "rstudio-r-session" // yes, this is duplicated in the API response, so be able to handle it
      ],
      metadata: {},
      resourceProfile: "custom",
      instanceId: ""
    }
  ],
  jobs_error: null,
  version: "2025.08.0-daily+81.pro5",
  commit: "96151a17d95fa8a1d79fd3042b7c03bcfdfe40fe", // pragma: allowlist secret
  build: "2042",
  release_name: "Sandyland Bluebonnet", // RIP Sandyland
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

export const MOCK_MODEL = zodSchemaModel.parse(MOCK_API_MODEL)

export const MOCK_GET_INFO = {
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
}

export const TEST_ROLE_ARNS = (): string[] => [
  "arn:aws:iam::123456789012:role/dev",
  "arn:aws:iam::123456789012:role/datascience",
  "arn:aws:iam::123456789012:role/admin",
  "arn:aws:iam::109876543210:role/manager",
  "arn:aws:iam::109876543210:role/supervisor"
]

export const TEST_INSTANCES = (): ZodDatabricksIntegration[] => [
  {
    type: "databricks",
    name: "main",
    url: "https://rstudio-partner-posit-default.cloud.databricks.com",
    issuer: "https://rstudio-partner-posit-default.cloud.databricks.com/oidc/v1",
    auth_url: "https://rstudio-partner-posit-default.cloud.databricks.com/oidc/v1/authorize",
    token_url: "https://rstudio-partner-posit-default.cloud.databricks.com/oidc/v1/token",
    authenticated: false,
    client_id: "b043a0b6-7ec0-4862-a3e8-3db21b38287a"
  },
  {
    type: "databricks",
    name: "aws",
    display_name: "Example",
    url: "https://my-databricks-instance.com",
    issuer: "https://my-databricks-instance.com/oidc/v1",
    auth_url: "https://my-databricks-instance.com/oidc/v1/authorize",
    token_url: "https://my-databricks-instance.com/oidc/v1/token",
    authenticated: false,
    client_id: "45e11c54-4ba1-44a9-8868-967ff7038d53"
  }
]

export const TEST_ACCOUNTS = (): ZodSnowflakeIntegration[] => [
  {
    type: "snowflake",
    account_id: "posit-software-pbc-dev",
    client_id: "NKMV",
    issuer: "https://posit-software-pbc-dev.snowflakecomputing.com/oauth",
    auth_url: "https://posit-software-pbc-dev.snowflakecomputing.com/oauth/authorize",
    token_url: "https://posit-software-pbc-dev.snowflakecomputing.com/oauth/token-request",
    display_name: "POSIT_SOFTWARE_PBC_DEV"
  },
  {
    type: "snowflake",
    account_id: "posit-software-pbc",
    client_id: "3bot",
    issuer: "https://posit-software-pbc.snowflakecomputing.com/oauth",
    auth_url: "https://posit-software-pbc.snowflakecomputing.com/oauth/authorize",
    token_url: "https://posit-software-pbc-dev.snowflakecomputing.com/oauth/token-request",
    display_name: "POSIT_SOFTWARE_PBC"
  }
]

export const TEST_ACCOUNTS_MAP = () => new Map(TEST_ACCOUNTS().map((account) => [account.account_id, account]))

export const TEST_ROLES = (): SnowflakeRole[] => [
  {
    account_id: "posit-software-pbc-dev",
    name: "ROLE",
    authenticated: false,
    oauth_client: null,
    uid: "snowflake-role-0",
    registered: false
  },
  {
    account_id: "posit-software-pbc-dev",
    name: "DEVELOPER",
    authenticated: false,
    oauth_client: null,
    uid: "snowflake-role-1",
    registered: false
  },
  {
    account_id: "posit-software-pbc-dev",
    name: '"APP GROUP - SNOWFLAKE-DEV - DEVELOPER"',
    authenticated: false,
    oauth_client: null,
    uid: "snowflake-role-2",
    registered: false
  },
  {
    account_id: "posit-software-pbc",
    name: "ROLE",
    authenticated: false,
    oauth_client: null,
    uid: "snowflake-role-3",
    registered: false
  },
  {
    account_id: "posit-software-pbc",
    name: "DEVELOPER",
    authenticated: false,
    oauth_client: null,
    uid: "snowflake-role-4",
    registered: false
  }
]

export const handlers: HttpHandler[] = [
  http.post("/oauth_integrations", () =>
    HttpResponse.json({
      result: true,
      providers: [
        /*
        {
          type: "databricks",
          integrations: TEST_INSTANCES()
        },
        {
          type: "snowflake",
          integrations: TEST_ACCOUNTS()
        },
        */
        {
          type: "custom",
          /*
          error: {
            code: 1,
            message: "test type-level error"
          },
          */
          integrations: [
            {
              type: "custom",
              name: "github",
              uid: "6e036dc5-080f-43f3-a7bc-c795cd550591",
              display_name: "GitHub",
              client_id: "Ov1233456789abcdefgh",
              client_secret: "abcdef0123456789",
              auth_url: "https://github.com/login/oauth/authorize",
              token_url: "https://github.com/login/oauth/access_token",
              authenticated: false,
              scopes: [
                "user",
                "Lorem ipsum dolor sit amet, consectetur adipiscing elit, sed do eiusmod tempor incididunt ut labore et dolore magna aliqua."
              ]
              /*
              error: {
                code: 1,
                message: "test integration-level error"
              }
              */
            }
          ]
        }
      ]
    })
  ),
  http.post("/aws_roles", () =>
    HttpResponse.json({
      result: true,
      roles_arns: TEST_ROLE_ARNS()
    })
  ),
  http.post("/databricks_instances", () =>
    HttpResponse.json({
      result: true,
      instances: TEST_INSTANCES()
    })
  ),
  http.post("/snowflake_accounts", () =>
    HttpResponse.json({
      result: true,
      accounts: TEST_ACCOUNTS()
    })
  ),
  http.post("/snowflake_roles", () =>
    HttpResponse.json({
      result: true,
      roles: TEST_ROLES(),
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
  http.post("get_info", () => HttpResponse.json(MOCK_GET_INFO)),
  http.get("/model", async () => {
    console.log("Fetching model...")
    await delay(1_000)
    return HttpResponse.json(MOCK_MODEL)
  })
]

export const MOCK_JOB_INFO = {
  id: "TG9jYWw6ZGJJeFRsTGY5NjVTVWJKUEdiOC00QT09", // pragma: allowlist secret
  cluster: "Local",
  name: "Session a12d4731(brice) - example1",
  user: "gheld",
  queues: [],
  workingDirectory: "/home/brice",
  host: "amd",
  status: "Running",
  pid: 4056908,
  command: "",
  exe: "/usr/lib/rstudio-server/bin/rserver-launcher",
  stdoutFile: "",
  stderrFile: "",
  stdin: "this is where stdin goes",
  args: [
    "--server-user",
    "rstudio-server",
    "--server-project-sharing",
    "1",
    "--server-shared-storage-path",
    "/srv/nfs4/shared/workbench-shared/",
    "--pam-sessions-enabled",
    "0",
    "--stdin",
    "--rserver-address",
    "http://10.10.30.21",
    "--rserver-tcp-port",
    "8787",
    "--rserver-verify-ssl-certs",
    "1",
    "--rserver-connection-timeout",
    "10",
    "--exec-path",
    "/usr/lib/rstudio-server/bin/pwb-code-server/bin/code-server",
    "--session-use-file-storage",
    "1",
    "--log-stderr",
    "--forward-environment",
    "1"
  ],
  environment: [
    {
      name: "RS_PORT_TOKEN",
      value: "13489b159199"
    },
    {
      name: "POSIT_ENCRYPTION_MINIMUM_VERSION",
      value: "0"
    },
    {
      name: "POSIT_ENCRYPTION_MAXIMUM_VERSION",
      value: "0"
    }
  ],
  placementConstraints: [],
  lastUpdateTime: "2025-06-11T19:29:19.713452Z",
  submissionTime: "2025-06-11T19:29:19.612035Z",
  exposedPorts: [],
  mounts: [],
  config: [],
  resourceLimits: [],
  tags: [
    "d5de8cfc78a31a12d4731", // pragma: allowlist secret
    "d5de8cfc78a31", // pragma: allowlist secret
    "a12d4731",
    "rstudio-r-session",
    "rstudio-r-session-name:example1",
    "rstudio-r-session-id:a12d4731",
    "rstudio-r-session" // yes, this is duplicated in the API response, so be able to handle it
  ],
  metadata: {},
  resourceProfile: "custom",
  instanceId: ""
}
