import { timestampOrIso8601ToNumber } from "@/lib/zod"
import type { ProjectRow, ProjectTableRow, SessionRow } from "./projects_table"

import { z } from "zod"

export const zodSchemaProject = z.object({
  name: z.string(),
  path: z.string(),
  display_name: z.string(),
  id: z.string(),
  original_id: z.string().optional(),
  is_shared: z.boolean().default(false),
  last_used: z.number(),
  last_used_today: z.boolean().default(false),
  owner: z.string(),
  url: z.string().optional(),
  canonical_path: z.string(),
  workbenches: z.array(z.string()).default([]),
  not_found: z.boolean().optional()
})

export const zodSchemaShareTime = z.object({
  user: z.string(),
  time: z.number()
})

export const zodSchemaSharedProject = z.object({
  shared_at: z.number(),
  project_dir: z.string(),
  project: z.string().nullable().optional(), // This is not in the original type, but it is in the API response
  project_id: z.string(),
  original_project_id: z.string(),
  shared_with: z.array(z.string()),
  share_times: z.array(zodSchemaShareTime),
  project_owner: z.string(),
  url: z.string(),
  canonical_path: z.string()
})

export const zodSchemaSession = z.object({
  display_name: z.string(),
  id: z.string(),
  url: z.string(),
  job_name: z.string().optional(),
  label: z.string().optional(),
  running: z.boolean(),
  executing: z.boolean().default(false),
  suspend_size: z.number().optional(),
  r_version: z.string().optional(),
  r_version_label: z.string().optional(),
  r_version_home: z.string().optional(),
  project: z.string().nullable().optional(), // TODO: verify this
  project_id: z.string().optional(),
  working_dir: z.string(),
  created: timestampOrIso8601ToNumber,
  last_used: z.number().optional(),
  workbench: z.enum(["RStudio", "VS Code", "JupyterLab", "Jupyter Notebook", "Positron"]).optional(),
  pending: z.boolean().default(false),
  job_status: z.string().optional(),
  job_id: z.string().optional(),
  job_start_time: z.string().optional(),
  activity_state: z.string().optional(),
  last_state_updated: z.number().optional(),
  status_detail: z.string().optional(),
  launch_parameters: z.any(), // Replace with the Zod schema for LaunchSpec if available
  jobs: z.array(z.any()).default([]) // Replace with the Zod schema for Job if available
})

export const zodSchemaRecentNotebooks = z.object({
  name: z.string(),
  path: z.string(),
  last_used: z.number()
})

export const zodSchemaModel = z.object({
  username: z.string(),
  systemUsername: z.string(),
  userDisplayName: z.string().nullable().optional(),
  sessions: z.array(zodSchemaSession),
  remaining_sessions: z.number(),
  shared_projects: z.array(zodSchemaSharedProject),
  projects: z.array(zodSchemaProject),
  notebooks: z.array(zodSchemaRecentNotebooks),
  // recently_published: z.array(PublishRecordSchema),
  // published_apps: z.array(PublishRecordSchema),
  // published_reports: z.array(PublishRecordSchema),
  // jobs: z.array(JobSchema),
  // jobs_error: RpcErrorSchema.nullable(),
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
  new_project_url: z.string(),
  new_session_url: z.string(),
  open_project_url: z.string(),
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
  workbenches: z.array(z.string()),
  clear_vscode_db_on_logout: z.boolean().optional(),
  clear_positron_db_on_logout: z.boolean().optional(),
  workbench_session_timeout_kill_hours: z.record(z.number()).optional(),
  error: z.string().optional()
})

export type ZodModel = z.infer<typeof zodSchemaModel>

export type ZodSession = z.infer<typeof zodSchemaSession>

/**
 * Computes the sessionStatus based on information within the session itself, as well
 * as the "launcher" and "suspending" flags
 *
 * @param session - the session object used for status calculation
 */
export interface ISessionState {
  name: string
  title: string
  description: string
  interactionEnabled: boolean
  navigationEnabled: boolean
  decoration?: string
}

/**
 * Computes the sessionStatus based on information within the session itself, as well
 * as the "launcher" and "suspending" flags
 *
 * @param session - the session object used for status calculation
 */
export function mapSessionToStatus(session: ZodSession): ISessionState & {
  color: "grey50" | "gold" | "orange-super-pale" | "red-orange" | "red" | "med-blue" | "olive"
  promptRequired: boolean
} {
  const { activity_state = "" } = session
  const activityState = activity_state.toLowerCase()

  const result: ISessionState & {
    color: "grey50" | "gold" | "orange-super-pale" | "red-orange" | "red" | "med-blue" | "olive"
    promptRequired: boolean
  } = {
    name: activityState || "launching",
    title: "",
    description: "",
    color: "grey50",
    promptRequired: true,
    interactionEnabled: true,
    navigationEnabled: false,
    decoration: ""
  }

  switch (activityState) {
    case "resume":
    case "resuming":
      result.title = "Resuming"
      result.color = "gold"
      result.description = "The session is currently being resumed. Large sessions could take a while to resume."
      result.interactionEnabled = false
      break
    case "suspend":
    case "suspending":
    case "saved":
      result.name = "suspending"
      result.color = "orange-super-pale"
      result.description = "The session is currently suspending to disk."
      result.interactionEnabled = false
      break
    case "shutdown":
    case "shutting_down":
    case "destroy_pending":
    case "ended":
      result.name = "shutting_down"
      result.title = "Shutting down"
      result.color = "red-orange"
      result.description = "The session is shutting down."
      result.interactionEnabled = false
      break
    case "kill":
    case "quitting":
      result.name = "quitting"
      result.color = "red"
      result.description = "The session is being forcefully quit."
      result.interactionEnabled = false
      break
    case "launch":
    case "launching":
      result.name = "launching"
      result.color = "med-blue"
      result.description = "The session is starting up"
      result.interactionEnabled = false
      break
    case "starting":
      result.color = "med-blue"
      result.description = "The session is starting up"
      result.interactionEnabled = false
      break
    case "pending": {
      result.color = "gold"
      result.description = `The session is starting up. 0 processes are in a pending state.`
      result.navigationEnabled = true
      break
    }
    case "running":
      if (session.executing) {
        result.title = "Executing"
        result.color = "olive"
        result.description = "The session is actively executing R code. The console is busy."
        // only allow direct link opening of launcher sessions if already active, otherwise we need to prompt
        result.promptRequired = false
      } else {
        result.title = "Active"
        result.color = "med-blue"
        result.description = "The session is running."
        result.promptRequired = false
      }
      result.navigationEnabled = true
      break
    case "suspended": {
      result.title = "Suspended"
      result.color = "orange-super-pale"
      result.description = "The session is suspended to disk."
      result.navigationEnabled = true
      break
    }
    case "killed":
    case "failed":
      result.name = "failed"
      result.color = "red-orange"
      result.description = "An error has caused this session to fail unexpectedly."
      result.navigationEnabled = true
      break
    case "canceled":
      result.color = "red-orange"
      result.description = "This session has been canceled "
      result.navigationEnabled = true
      break
    case "finished":
      result.color = "olive"
      result.description = "All processes are finished for this session."
      result.navigationEnabled = true
      break
  }

  if (!result.title) {
    result.title = result.name[0].toUpperCase() + result.name.slice(1)
  }
  return result
}

export const mapModelToSessions = (model: ZodModel): ProjectTableRow[] => {
  const projects = model.projects.map((project) => ({
    id: project.id,
    name: project.name,
    directory: project.canonical_path,
    usedAt: project.last_used,
    createdAt: undefined, // TODO: This is not available in the project model
    owner: project.owner
  }))

  const sharedProjects = model.shared_projects.map((project) => {
    return {
      id: project.project_id,
      name: project.project_dir.slice(project.project_dir.lastIndexOf("/") + 1),
      directory: project.canonical_path,
      usedAt: undefined, // TODO: This is not available in the shared project model
      createdAt: project.shared_at, // TODO: This is the time the project was shared, not the created time
      owner: project.project_owner
    }
  })

  const notebooks = model.notebooks.map((notebook) => {
    return {
      id: "notebook: " + notebook.path + "/" + notebook.name,
      name: notebook.name,
      directory: notebook.path,
      usedAt: notebook.last_used,
      createdAt: undefined,
      owner: "Me"
    }
  })

  const sessions: SessionRow[] = model.sessions.map((session) => {
    const project =
      projects.find((p) => p.id === session.project) ??
      sharedProjects.find((p) => p.id === session.project) ??
      notebooks.find((p) => p.id === session.project)

    return {
      id: session.id,
      type: "session",
      url: session.url,
      name: project?.name,
      projectId: session.project,
      sessionName: session.display_name,
      directory: session.working_dir,
      usedAt: session.last_used,
      createdAt: session.created,
      runtime: session.r_version ? `R ${session.r_version}` : undefined, // TODO: This is just R. This R label can also be improved.
      status: mapSessionToStatus(session),
      workbench: session.workbench,
      owner: project?.owner
    }
  })

  const projectIds = sessions.map((s) => s.projectId)
  const projectRows: ProjectRow[] = [...projects, ...sharedProjects, ...notebooks].map((project) => ({
    type: "project",
    id: project.id,
    name: project.name,
    owner: project.owner,
    directory: project.directory,
    usedAt: project.usedAt,
    createdAt: project.createdAt
  }))

  return sessions.concat(projectRows.filter((p) => !projectIds.includes(p.id)))
}
