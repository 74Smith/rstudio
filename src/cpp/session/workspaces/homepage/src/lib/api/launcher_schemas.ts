import z from "zod"
import { Workbenches } from "../workbenches"

export const zodSchemaPlacementConstraint = z.object({
  name: z.string(),
  value: z.string().optional(),
  options: z.array(z.string()).default([])
})

export type ZodPlacementConstraint = z.infer<typeof zodSchemaPlacementConstraint>

export const zodSchemaResourceLimit = z.object({
  type: z.string(),
  value: z.string().optional(),
  defaultValue: z.string().optional(),
  maxValue: z.string().optional()
})

export type ZodResourceLimit = z.infer<typeof zodSchemaResourceLimit>

export const zodSchemaResourceProfile = z.object({
  name: z.string(),
  displayName: z.string().optional(),
  limits: z.array(zodSchemaResourceLimit).default([]),
  queue: z.string().optional(),
  placementConstraints: z.array(zodSchemaPlacementConstraint).default([]),
  validationErrors: z.array(z.string()).default([])
})

export type ZodResourceProfile = z.infer<typeof zodSchemaResourceProfile>

export const zodSchemaSessionLang = z.object({
  name: z.string(),
  available: z.boolean()
})

export const zodSchemaWorkbenchDefaults = z.object({
  default_cluster: z.string(),
  default_image: z.string(),
  allow_insecure_context: z.boolean().optional().default(false),
  lang: zodSchemaSessionLang.optional()
})

export type ZodWorkbenchDefaults = z.infer<typeof zodSchemaWorkbenchDefaults>

export const zodSchemaWorkbenchInfo = z.object({
  supports_interactive_sessions: z.boolean(),
  supports_adhoc_jobs: z.boolean()
})

export type ZodWorkbenchInfo = z.infer<typeof zodSchemaWorkbenchInfo>

export const zodSchemaImage = z.object({
  image: z.string(),
  workbenches: z.record(z.enum(Workbenches), zodSchemaWorkbenchInfo.optional())
})

export type ZodImage = z.infer<typeof zodSchemaImage>

export const zodSchemaClusterConfig = z.object({
  name: z.string(),
  valueType: z.string(),
  value: z.string().optional()
})

export const zodSchemaCluster = z.object({
  name: z.string(),
  type: z.string(),
  placementConstraints: z.array(zodSchemaPlacementConstraint).nullable().default([]),
  queues: z.array(z.string()).default([]),
  defaultQueue: z.string().optional(),
  images: z.array(zodSchemaImage),
  resourceLimits: z.array(zodSchemaResourceLimit).nullable().default([]),
  supportsContainers: z.boolean(),
  config: z.array(zodSchemaClusterConfig).default([]),
  defaultImage: z.string().optional(),
  allowUnknownImages: z.boolean().optional().default(false),
  resourceProfiles: z.array(zodSchemaResourceProfile).optional().default([]),
  workbenches: z.record(z.enum(Workbenches), zodSchemaWorkbenchInfo.optional()),
  containersUseHostNetwork: z.boolean().optional()
})

export type ZodCluster = z.infer<typeof zodSchemaCluster>

export const zodSchemaVersion = z.object({
  major: z.number(),
  minor: z.number(),
  patch: z.number().optional(),
  build: z.number().optional(),
  revision: z.string().optional()
})

export const zodSchemaGetInfoResult = z.object({
  clusters: z.array(zodSchemaCluster),
  result: z.boolean(),
  version: zodSchemaVersion,
  workbenches: z.record(z.enum(Workbenches), zodSchemaWorkbenchDefaults.optional())
})

export type ZodGetInfoResult = z.infer<typeof zodSchemaGetInfoResult>

export const zodSchemaInternalError = z.object({
  category: z.string(),
  code: z.number(),
  location: z.string(),
  message: z.string()
})

export const zodSchemaServerError = z.object({
  code: z.number(),
  message: z.string(),
  error: zodSchemaInternalError,
  properties: z.record(z.string(), z.any())
})

export const zodSchemaErrorResult = z.object({
  error: zodSchemaServerError
})

export const zodSchemaDatabricksInstance = z.object({
  name: z.string(),
  url: z.string(),
  display_name: z.string().optional(),
  authenticated: z.boolean()
})

export const zodSchemaSnowflakeAccount = z.object({
  account_id: z.string(),
  client_id: z.string(),
  auth_url: z.string(),
  issuer: z.string(),
  display_name: z.string().optional()
})

export const zodSchemaSnowflakeRole = z.object({
  account_id: z.string(),
  name: z.string(),
  authenticated: z.boolean(),
  account_display_name: z.string().optional(),
  uid: z.string(),
  registered: z.boolean()
})

export const zodSchemaSnowflakeAccountOptions = z.object({
  id: z.string(),
  display_name: z.string().optional(),
  roles: z.array(zodSchemaSnowflakeRole)
})

export const zodSchemaLaunchSpec = z.object({
  cluster: z.string(),
  container_image: z.string(),
  default_image: z.string(),
  container_images: z.array(z.string()),
  placement_constraints: z.array(zodSchemaPlacementConstraint),
  queues: z.array(z.string()),
  name: z.string(),
  resource_limits: z.array(zodSchemaResourceLimit),
  resource_profile: z.string().optional(),
  aws_role: z.string().optional(),
  databricks_instance: z.string().optional(),
  snowflake_account: z.string().optional(),
  snowflake_role: z.string().optional()
})

export type ZodLaunchSpec = z.infer<typeof zodSchemaLaunchSpec>
