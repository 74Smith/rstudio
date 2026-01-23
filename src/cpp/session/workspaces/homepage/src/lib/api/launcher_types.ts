/*
 * model.ts
 *
 * Copyright (C) 2022 by RStudio, PBC
 *
 * Unless you have received this program directly from RStudio pursuant
 * to the terms of a commercial license agreement with RStudio, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

export interface PlacementConstraint {
  name: string
  value?: string
}

export interface ResourceLimit {
  type: string
  value?: string
  defaultValue?: string
  maxValue?: string
}

export interface ResourceProfile {
  name: string
  displayName?: string
  limits?: ResourceLimit[]
  queue?: string
  placementConstraints?: PlacementConstraint[]
  validationErrors?: string[]
}

export interface SessionLang {
  name: string
  available: boolean
}

export interface WorkbenchDefaults {
  default_cluster: string
  default_image: string
  allow_insecure_context?: boolean
  lang?: SessionLang
}

export interface WorkbenchInfo {
  supports_interactive_sessions: boolean
  supports_adhoc_jobs: boolean
}

export interface Image {
  image: string
  workbenches: Record<string, WorkbenchInfo | undefined>
}

export interface ClusterConfig {
  name: string
  valueType: string
  value?: string
}

export interface Cluster {
  name: string
  type: string
  placementConstraints: PlacementConstraint[] | null
  queues?: string[]
  defaultQueue?: string
  images: Image[]
  resourceLimits: ResourceLimit[] | null
  supportsContainers: boolean
  config?: ClusterConfig[]
  defaultImage?: string
  allowUnknownImages?: boolean
  resourceProfiles?: ResourceProfile[]
  workbenches: Record<string, WorkbenchInfo | undefined>
  containersUseHostNetwork?: boolean
}

export interface Version {
  major: number
  minor: number
  patch?: number
  build?: number
  revision?: string
}

export interface InfoResult {
  clusters: Cluster[]
  result: boolean
  version: Version
  workbenches: Record<string, WorkbenchDefaults | undefined>
}

export interface InternalError {
  category: string
  code: number
  location: string
  message: string
}

export interface ServerError {
  code: number
  message: string
  error: InternalError
  properties?: Record<string, unknown>
}

export interface ErrorResult {
  error: ServerError
}

export interface OAuthClient {
  startAuthCodeFlow(): Promise<string>
  cancel(): void
  clearTokens(): Promise<void>
}

export interface DatabricksInstance {
  name: string
  url: string
  display_name?: string
  authenticated: boolean
  oauth_client: OAuthClient | null
}

export interface SnowflakeAccountOptions {
  id: string
  display_name?: string
  roles: SnowflakeRole[]
}

export interface SnowflakeAccount {
  account_id: string
  client_id: string
  auth_url: string
  issuer: string
  display_name?: string
}

export interface SnowflakeRole {
  account_id: string
  name: string
  authenticated: boolean
  account_display_name?: string
  oauth_client: OAuthClient | null
  uid: string
  registered: boolean
}

export const ShowClusterTypes = {
  All: "all",
  Interactive: "interactive",
  NonInteractive: "non-interactive"
} as const

export type ShowClusterType = (typeof ShowClusterTypes)[keyof typeof ShowClusterTypes]

export interface LaunchInput {
  default_names: string[]
  launch_spec: LaunchSpec | null
  show_clusters: ShowClusterType
  workbenches: string[]
  show_workbenches: boolean
  aws_roles?: string[]
  default_aws_role?: string | null
  databricks_instances?: DatabricksInstance[]
  default_databricks_instance?: string | null
  last_used_container_images?: Record<string, string>
  snowflake_roles?: SnowflakeRole[]
  default_snowflake_account?: string | null
}

export interface LaunchSpec {
  cluster: string
  container_image: string
  default_image: string
  container_images: string[]
  placement_constraints: PlacementConstraint[]
  queues: string[]
  name: string
  resource_limits: ResourceLimit[]
  resource_profile?: string
  aws_role?: string
  databricks_instance?: string
  snowflake_account?: string
  snowflake_role?: string
}

export interface LauncherUIOptions {
  fieldset_class: string
  form_group_class: string
  input_addon_class: string
  input_hint_class: string
  input_hint_error_class: string
  job_name_label: string
  job_name_placeholder: string
  label_class: string
  link_label_class: string
  select_class: string
  show_legend: boolean
  table_layout: boolean
  textbox_class: string
  textbox_error_class: string
}

export interface LaunchSessionResult {
  result: boolean
}

export function createTestPlacementConstraint(input: Partial<PlacementConstraint>): PlacementConstraint {
  return {
    name: "",
    ...input
  }
}

export function createTestResourceLimit(input: Partial<ResourceLimit>): ResourceLimit {
  return {
    type: "cpu",
    ...input
  }
}

export function createTestResourceProfile(input: Partial<ResourceProfile>): ResourceProfile {
  return {
    name: "default",
    displayName: "Default",
    limits: [],
    ...input
  }
}

export function createTestCluster(input: Partial<Cluster>): Cluster {
  return {
    name: "Local",
    type: "Local",
    placementConstraints: [],
    queues: [],
    images: [],
    resourceLimits: [],
    supportsContainers: true,
    defaultImage: "",
    allowUnknownImages: true,
    resourceProfiles: [],
    workbenches: {
      RStudio: {
        supports_interactive_sessions: true,
        supports_adhoc_jobs: true
      }
    },
    ...input
  }
}

export function createTestInfoResult(input: Partial<InfoResult>): InfoResult {
  return {
    clusters: [
      {
        supportsContainers: false,
        queues: [],
        resourceLimits: [],
        placementConstraints: [],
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
            supports_interactive_sessions: false,
            supports_adhoc_jobs: true
          },
          Positron: {
            supports_interactive_sessions: false,
            supports_adhoc_jobs: true
          }
        },
        images: [],
        defaultImage: "",
        allowUnknownImages: false
      }
    ],
    result: true,
    version: { major: 0, minor: 0 },
    workbenches: {
      RStudio: {
        default_cluster: "Local",
        default_image: "",
        lang: { name: "R", available: true }
      }
    },
    ...input
  }
}
