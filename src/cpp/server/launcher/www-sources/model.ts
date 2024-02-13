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

interface PlacementConstraint {
   name: string;
   value?: string;
}

interface ResourceLimit {
   type: string;
   value?: string;
   defaultValue?: string;
   maxValue?: string;
}

interface ResourceProfile {
   name: string;
   displayName?: string;
   limits: Array<ResourceLimit>;
   queue?: string;
   placementConstraints?: Array<PlacementConstraint>;
}

interface SessionLang {
   name: string;
   available: boolean;
}

interface WorkbenchDefaults {
   default_cluster: string;
   default_image: string;
   lang?: SessionLang;
}

interface WorkbenchInfo {
   supports_interactive_sessions: boolean;
   supports_adhoc_jobs: boolean;
}

interface Image {
   image: string;
   workbenches: Map<string, WorkbenchInfo>;
}

interface Cluster {
   name: string;
   type: string;
   placementConstraints: Array<PlacementConstraint>;
   queues: Array<string>;
   defaultQueue?: string;
   images: Array<Image>;
   resourceLimits: Array<ResourceLimit>;
   supportsContainers: boolean; 
   defaultImage: string;
   allowUnknownImages: boolean;
   resourceProfiles: Array<ResourceProfile>;
   workbenches: Map<string, WorkbenchInfo>;
}

interface Version {
   major: number;
   minor: number;
}

interface InfoResult {
   clusters: Cluster[];
   result: boolean;
   version: Version;
   workbenches: Record<string, WorkbenchDefaults>;
}

interface InternalError {
   category: string;
   code: number;
   location: string;
   message: string;
}

interface ServerError {
   code: number;
   error: InternalError;
   message: string;
}

interface ErrorResult {
   error: ServerError; 
}

interface OAuthClient {
   startAuthCodeFlow(): Promise<string>;
}

interface DatabricksInstance {
   name: string;
   display_name?: string;
   url: string;
   authenticated: boolean;
   oauth_client?: OAuthClient;
}

interface SnowflakeAccount {
   accountId: string;
   authenticated: boolean;
   role: string;
   display_name?: string;
   oauth_client?: OAuthClient;
}

enum ShowClusterType {
   All = "all",
   Interactive = "interactive",
   NonInteractive= "non-interactive"
}

interface LaunchInput {
   default_names: Array<string>;
   launch_spec: LaunchSpec | null;
   show_clusters: ShowClusterType;
   workbenches: Array<string>;
   show_workbenches: Boolean;
   aws_roles?: Array<string>;
   default_aws_role?: string | null;
   databricks_instances?: Array<DatabricksInstance>;
   default_databricks_instance?: string | null;
   last_used_container_images?: Record<string, string>;
   snowflake_accounts?: Array<SnowflakeAccount>;
   default_snowflake_account?: string | null;
}

interface LaunchSpec {
   cluster: string;
   container_image: string;
   default_image: string;
   container_images: string[];
   placement_constraints: Array<PlacementConstraint>;
   queues: Array<string>;
   name: string;
   resource_limits: Array<ResourceLimit>;
   resource_profile?: string;
   aws_role?: string;
   databricks_instance?: string;
   snowflake_account?: string;
   snowflake_role?: string;
}

interface LauncherUIOptions {
   fieldset_class: string;
   form_group_class: string;
   input_addon_class: string;
   input_hint_class: string;
   input_hint_error_class: string;
   job_name_label: string;
   job_name_placeholder: string;
   label_class: string;
   link_label_class: string;
   select_class: string;
   show_legend: boolean;
   table_layout: boolean;
   textbox_class: string;
   textbox_error_class: string;
}

