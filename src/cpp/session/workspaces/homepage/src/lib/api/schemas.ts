import z from "zod"
import { Positron, Workbenches } from "../workbenches"
import { timestampOrIso8601ToNumber } from "../zod"

export function safeArray<T extends z.ZodType>(schema: T) {
  return z.preprocess((val) => {
    const array = Array.isArray(val) ? val : [val]
    return array.filter((item: unknown): item is T => {
      const parsed = schema.safeParse(item)
      if (!parsed.success) {
        console.warn("Filtered out invalid item:", item, parsed.error)
      }
      return parsed.success
    })
  }, z.array(schema))
}

export const zodSchemaProject = z.object({
  canonical_path: z.string(),
  created: timestampOrIso8601ToNumber.optional(),
  display_name: z.string(),
  editors: z.array(z.enum(Workbenches)).default([Positron]),
  id: z.string(),
  last_editor: z.enum(Workbenches).default(Positron),
  is_shared: z.boolean().default(false),
  last_used: z.number().nullable(),
  last_used_today: z.boolean().default(false),
  name: z.string(),
  not_found: z.boolean().optional(),
  original_id: z.string().optional(),
  owner: z.string(),
  path: z.string(),
  workbenches: z.array(z.enum(Workbenches)).default([Positron]),
  url: z.string().optional()
})

export type ZodRecentProject = z.infer<typeof zodSchemaProject>

export type ZodRecentProjectMultiId = ZodRecentProject & { ids: Map<string, string> }

export const zodSchemaShareTime = z.object({
  user: z.string(),
  time: z.number()
})

export const zodSchemaSharedProject = z.object({
  // this property exists but it's some random value
  created: timestampOrIso8601ToNumber,
  shared_at: timestampOrIso8601ToNumber,
  project_id: z.string(),
  project_dir: z.string(),
  project_file: z.string().optional(),
  project: z.string().nullable().optional(), // This is not in the original type, but it is in the API response
  original_project_id: z.string(),
  shared_with: z.array(z.string()),
  share_times: z.array(zodSchemaShareTime),
  project_owner: z.string()
})

const zodLauncherPlacementConstraint = z.object({
  name: z.string(),
  value: z.string().optional()
})

const zodLauncherResourceLimit = z.object({
  type: z.string(),
  value: z.string().optional(),
  defaultValue: z.string().optional(),
  maxValue: z.string().optional()
})

export const zodLaunchSpec = z.object({
  cluster: z.string(),
  container_image: z.string().optional(),
  default_image: z.string().optional(),
  container_images: z.array(z.string()).default([]),
  placement_constraints: z.array(zodLauncherPlacementConstraint).default([]),
  queues: z.array(z.string()).default([]),
  name: z.string(),
  resource_limits: z.array(zodLauncherResourceLimit).default([]),
  resource_profile: z.string().optional(),
  aws_role: z.string().optional(),
  databricks_instance: z.string().optional(),
  snowflake_account: z.string().optional(),
  snowflake_role: z.string().optional()
})

export const zodSchemaJobStatus = z.enum([
  "Canceled",
  "Failed",
  "Finished",
  "Killed",
  "Pending",
  "Running",
  "Suspended"
])

export const zodSchemaPlacementConstraint = z.object({
  name: z.string(),
  value: z.string().optional()
})

export const zodSchemaResourceLimit = z.object({
  type: z.string(),
  value: z.string().optional(),
  defaultValue: z.string().optional(),
  maxValue: z.string().optional()
})

export const zodSchemaJob = z.object({
  args: z.array(z.string()),
  command: z.string(),
  cluster: z.string(),
  // environment: EnvVar[]
  exe: z.string(),
  exitCode: z.number().optional(),
  host: z.string(),
  id: z.string(),
  lastUpdateTime: timestampOrIso8601ToNumber,
  name: z.string(),
  pid: z.number().optional(),
  queues: z.array(z.string()),
  status: zodSchemaJobStatus,
  statusMessage: z.string().optional(),
  stdin: z.string(),
  submissionTime: timestampOrIso8601ToNumber,
  tags: z.array(z.string()),
  user: z.string(),
  workingDirectory: z.string(),
  resourceLimits: z.array(zodSchemaResourceLimit).default([]),
  placementConstraints: z.array(zodSchemaPlacementConstraint).default([]),
  resourceProfile: z.string().optional(),
  auditing_status: z.string().optional(),
  container: z
    .object({
      image: z.string()
    })
    .optional()
})

export const zodSchemaSession = z.object({
  display_name: z.string(),
  id: z.string(),
  url: z.string(),
  job_name: z.string().optional(),
  label: z.string().optional(),
  running: z.boolean().default(false),
  executing: z.boolean().default(false),
  suspend_size: z.number().optional(),
  r_version: z.string().optional(),
  r_version_label: z.string().optional(),
  r_version_home: z.string().optional(),
  save_prompt_required: z.boolean().default(false),
  // can be an empty string, which we want to treat like undefined
  project: z
    .string()
    .nullable()
    // eslint-disable-next-line @typescript-eslint/prefer-nullish-coalescing
    .transform((val) => val || undefined)
    .optional(), // TODO: verify this
  project_id: z.string().optional(),
  working_dir: z.string(),
  created: timestampOrIso8601ToNumber,
  last_used: z.number().optional(),
  workbench: z.enum(Workbenches).optional(),
  pending: z.boolean().default(false),
  job_status: z.string().optional(),
  job_id: z.string().optional(),
  job_start_time: z.string().optional(),
  activity_state: z.string().optional(),
  last_state_updated: z.number().optional(),
  status_detail: z.string().optional(),
  launch_parameters: zodLaunchSpec.optional().catch(undefined),
  jobs: z.array(zodSchemaJob).default([])
})

export const zodSchemaRecentNotebooks = z.object({
  name: z.string(),
  path: z.string(),
  last_used: z.number()
})

export const zodSchemaApiError = z.object({
  code: z.number(),
  message: z.string(),
  location: z.string().optional(),
  category: z.string().optional(),
  error: z.any().optional() // TODO: Recursive
})

export type ZodApiError = z.infer<typeof zodSchemaApiError>

export const zodSchemaRpcError = z.object({
  error: zodSchemaApiError
})

export type ZodRpcError = z.infer<typeof zodSchemaRpcError>

export const zodSchemaModel = z.object({
  username: z.string(),
  systemUsername: z.string(),
  userDisplayName: z.string().nullable().optional(),
  sessions: safeArray(zodSchemaSession).default([]),
  remaining_sessions: z.number().default(0),
  shared_projects: safeArray(zodSchemaSharedProject),
  projects: safeArray(zodSchemaProject),
  notebooks: safeArray(zodSchemaRecentNotebooks),
  recently_published: safeArray(z.any()).default([]), // recently_published: z.array(PublishRecordSchema),
  published_apps: safeArray(z.any()).default([]), // published_apps: z.array(PublishRecordSchema),
  published_reports: safeArray(z.any()).default([]), // published_reports: z.array(PublishRecordSchema),
  jobs: safeArray(zodSchemaJob).default([]),
  jobs_error: zodSchemaRpcError.nullable(),
  launcher_sessions: z.boolean(),
  commit: z.string(),
  version: z.string(),
  release_name: z.string(),
  copyright_year: z.string(),
  debug_build: z.boolean(),
  build: z.string(),
  timestamp: z.number(),
  empty_project_id: z.string(),
  workspaces_project_id: z.string(),
  new_project_url: z.string().optional(),
  new_session_url: z.string().optional(),
  open_project_url: z.string().optional(),
  has_sessions: z.boolean().default(false),
  has_projects: z.boolean().default(false),
  has_apps: z.boolean().default(false),
  has_reports: z.boolean().default(false),
  has_published: z.boolean().default(false),
  has_active_jobs: z.boolean().default(false),
  has_completed_jobs: z.boolean().default(false),
  // active_jobs: z.array(JobSchema),
  // completed_jobs: z.array(JobSchema),
  short_commit: z.string().optional(),
  workbenches: safeArray(z.enum(Workbenches)),
  clear_vscode_db_on_logout: z.boolean().optional(),
  clear_positron_db_on_logout: z.boolean().optional(),
  workbench_session_timeout_kill_hours: z.record(z.string(), z.number()).optional(),
  error: z.string().optional(),
  user_limit_status: z.number().default(-1),
  session_use_file_storage: z.boolean().optional()
})

export type ZodModel = z.infer<typeof zodSchemaModel>

export type ZodSession = z.infer<typeof zodSchemaSession>

export type ZodLaunchParameters = z.infer<typeof zodLaunchSpec>

export type ZodJobStatus = z.infer<typeof zodSchemaJobStatus>

export type ZodJob = z.infer<typeof zodSchemaJob>

// --------- regular jobs ----------
export const zodSchemaJobInfo = zodSchemaJob.extend({
  stdoutFile: z.string(),
  stderrFile: z.string(),
  exposedPorts: z.array(
    z.object({
      protocol: z.string(),
      targetPort: z.number()
    })
  ),
  instanceId: z.string(),
  mounts: z.array(
    z.object({
      mountPath: z.string(),
      readOnly: z.boolean(),
      mountSource: z.object({
        source: z.object({
          host: z.string().optional(),
          path: z.string().optional()
        }),
        type: z.string().optional()
      })
    })
  ),
  // I don't know what types these are supposed to be
  config: z.array(z.any()),
  metadata: z.record(z.string(), z.any()) // I don't know what this is
})

export type ZodJobInfo = z.infer<typeof zodSchemaJobInfo>

export const zodSchemaGetJobResult = z.object({
  job: zodSchemaJobInfo
})

export type ZodGetJobResult = z.infer<typeof zodSchemaGetJobResult>

export const zodSchemaGetJobsResult = z.object({
  jobs: z.array(zodSchemaJobInfo)
})

export type ZodGetJobsResult = z.infer<typeof zodSchemaGetJobsResult>

export const zodSchemaGetCompletedAuditedJobsResponse = z.object({
  result: z.boolean().optional().default(false),
  error: zodSchemaApiError.optional(),
  audited_jobs: z.array(zodSchemaJob).default([])
})

export type GetCompletedAuditedJobsResponse = z.infer<typeof zodSchemaGetCompletedAuditedJobsResponse>

export const zodSchemaJobOutput = z.object({
  jobId: z.string().optional(),
  output: z.string(),
  outputSource: z.string().optional(),
  outputType: z.string(),
  truncated: z.boolean().optional()
})

export type ZodJobOutput = z.infer<typeof zodSchemaJobOutput>

export const zodSchemaJobResources = z.object({
  jobId: z.string(),
  cpuPercent: z.number().optional(),
  cpuTime: z.number().optional(),
  virtualMemory: z.number().optional(),
  residentMemory: z.number().optional()
})

export type ZodJobResources = z.infer<typeof zodSchemaJobResources>

// --------- audited jobs ----------
export const zodSchemaAuditedJob = zodSchemaJobInfo.extend({
  environment: z.array(
    z.object({
      name: z.string(),
      value: z.string().optional()
    })
  )
})

export type ZodAuditedJob = z.infer<typeof zodSchemaAuditedJob>

export const zodSchemaGetAuditedJobResult = z.object({
  audited_job: zodSchemaAuditedJob,
  result: z.boolean()
})

export type ZodGetAuditedJobResult = z.infer<typeof zodSchemaGetAuditedJobResult>

export const zodSchemaPackage = z.object({
  name: z.string(),
  version: z.string()
})

export const zodSchemaAuditingDetails = z.object({
  environment: z
    .object({
      summary: z.object({
        locale: z.string(),
        env: z.array(
          z.object({
            name: z.string(),
            value: z.string().optional()
          })
        ),
        kernel: z.object({
          architecture: z.string(),
          release: z.string(),
          version: z.string()
        }),
        os: z.object({
          architecture: z.string().optional(),
          name: z.string(),
          release: z.string(),
          vendor: z.string(),
          version: z.string()
        }),
        python_environment: z.object({
          version: z.string(),
          packages: z.array(zodSchemaPackage).nullable()
        }),
        r_environment: z.object({
          version: z.string(),
          packages: z.array(zodSchemaPackage).nullable(),
          blas_lib: z.string().nullable(),
          lapack_lib: z.string().nullable(),
          lib_paths: z.array(z.string()).nullable()
        })
      })
    })
    .optional(),
  script_output: z.object({
    user_defined_data: z
      .array(
        z.object({
          file_name: z.string(),
          file_contents: z.string() // Base64-encoded file contents
        })
      )
      .optional(),
    signing: z
      .object({
        algorithm: z.string(),
        signature: z.string(),
        public_key_id: z.string(),
        verification_error: z.string(),
        verified: z.boolean()
      })
      .optional()
  })
})

export type ZodAuditingDetails = z.infer<typeof zodSchemaAuditingDetails>

export const zodSchemaGetAuditedJobDetailsResult = z.object({
  audit_details: zodSchemaAuditingDetails,
  result: z.boolean()
})

export type ZodGetAuditedJobDetailsResult = z.infer<typeof zodSchemaGetAuditedJobDetailsResult>

/*
{
  result: {
    ---------- database name ---------- ----------- stringified JSON of stores -------------
    "vscode-web-state-db--9639e76":     "{\"ItemTable\":\"{\\\"__$__isNewStorageMarker... }"
    "vscode-web-state-db-empty-window": "{\"ItemTable\":\"{\\\"__$__isNewStorageMarker... }"
    "vscode-web-state-db-global":       "{\"ItemTable\":\"{\\\"__$__isNewStorageMarker... }"
  }
}
*/

const zodSchemaCodeOssDbStoreEntry = z.string().transform((contents) =>
  z
    .record(
      z.string(), // key name
      z.string().transform((val) => JSON.parse(val) as string) // key value, which is a string that has been JSON stringified :O
    )
    .parse(JSON.parse(contents))
)

export type ZodCodeOssDbStoreEntry = z.infer<typeof zodSchemaCodeOssDbStoreEntry>

const zodSchemaCodeOssDbEntry = z.string().transform((contents) =>
  z
    .record(
      z.string(), // store name
      zodSchemaCodeOssDbStoreEntry // stringified store contents
    )
    .parse(JSON.parse(contents))
)

export type ZodCodeOssDbEntry = z.infer<typeof zodSchemaCodeOssDbEntry>

export const zodSchemaCodeOssDbState = z.record(
  z.string(), // database name
  zodSchemaCodeOssDbEntry // stringified JSON of stores
)

export type ZodCodeOssDbState = z.infer<typeof zodSchemaCodeOssDbState>

export const zodSchemaCodeOssDbResult = z.object({
  result: zodSchemaCodeOssDbState
})

export type ZodCodeOssDbResult = z.infer<typeof zodSchemaCodeOssDbResult>

export const zodSchemaSessionLastSeen = z.object({
  sessionId: z.string(),
  lastSeen: timestampOrIso8601ToNumber,
  username: z.string()
})

export type ZodSessionLastSeen = z.infer<typeof zodSchemaSessionLastSeen>

export const zodSchemaGetLastSeenResponse = z.object({
  success: z.boolean(),
  timeouts: z.array(zodSchemaSessionLastSeen)
})

export type ZodGetLastSeenResponse = z.infer<typeof zodSchemaGetLastSeenResponse>

export type OAuthIntegrationType = "databricks" | "snowflake" | "custom"

const zodSchemaBaseOAuthIntegration = z.object({
  type: z.enum(["databricks", "snowflake", "custom"]),
  display_name: z.string().optional(),
  uid: z.string().optional(),
  client_id: z.string(),
  client_secret: z.string().optional(),
  issuer: z.string().optional(),
  auth_url: z.string(),
  token_url: z.string(),
  error: zodSchemaApiError.optional()
})

export type ZodBaseOAuthIntegration = z.infer<typeof zodSchemaBaseOAuthIntegration>

export const zodSchemaCustomOAuthIntegration = zodSchemaBaseOAuthIntegration.extend({
  type: z.literal("custom"),
  issuer: z.string(),
  name: z.string().optional(),
  authenticated: z.boolean(),
  scopes: z.array(z.string())
})

export type ZodCustomOAuthIntegration = z.infer<typeof zodSchemaCustomOAuthIntegration>

export const zodSchemaDatabricksIntegration = zodSchemaBaseOAuthIntegration.extend({
  type: z.literal("databricks"),
  url: z.string(),
  name: z.string(),
  authenticated: z.boolean(),
  scopes: z.array(z.string()).optional()
})

export type ZodDatabricksIntegration = z.infer<typeof zodSchemaDatabricksIntegration>

export const zodSchemaSnowflakeIntegration = zodSchemaBaseOAuthIntegration.extend({
  type: z.literal("snowflake"),
  issuer: z.string(),
  account_id: z.string()
})

export type ZodSnowflakeIntegration = z.infer<typeof zodSchemaSnowflakeIntegration>

export const zodSchemaOAuthIntegration = z.discriminatedUnion("type", [
  zodSchemaCustomOAuthIntegration,
  zodSchemaDatabricksIntegration,
  zodSchemaSnowflakeIntegration
])

export type ZodOAuthIntegration = z.infer<typeof zodSchemaOAuthIntegration>

export const zodSchemaOAuthProviders = z.object({
  error: zodSchemaApiError.optional(),
  type: z.enum(["databricks", "snowflake", "custom"]),
  integrations: z.array(zodSchemaOAuthIntegration).default([])
})

export type ZodOAuthProvider = z.infer<typeof zodSchemaOAuthProviders>

export const zodSchemaOAuthIntegrationsResult = z.object({
  error: zodSchemaApiError.optional(),
  result: z.boolean(),
  providers: z.array(zodSchemaOAuthProviders).default([])
})

export type ZodOAuthIntegrationsResult = z.infer<typeof zodSchemaOAuthIntegrationsResult>
