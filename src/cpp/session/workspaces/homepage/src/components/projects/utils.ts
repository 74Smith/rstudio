import type { ZodModel, ZodSession } from "@/lib/api/schemas"
import type { ProjectRow, ProjectTableRow, SessionRow } from "./projects_table"

import { JupyterLab, RStudio, type Workbench } from "@/lib/workbenches"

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

export const mapModelToSessions = (
  model: ZodModel
): { rows: ProjectTableRow[]; sessions: SessionRow[]; projects: ProjectRow[] } => {
  const projects = model.projects.map((project): ProjectRow => {
    return {
      type: "project",
      id: project.id,
      workbenches: project.workbenches as Workbench[], // TODO
      name: project.name,
      path: project.path,
      usedAt: project.last_used,
      createdAt: undefined, // TODO: This is not available in the project model
      owner: project.owner
    }
  })

  const sharedProjects = model.shared_projects.map((project): ProjectRow => {
    return {
      type: "project",
      id: project.project_id,
      workbenches: [RStudio], // TODO: hardcoded, is it correct?
      name: project.project_dir.slice(project.project_dir.lastIndexOf("/") + 1),
      path: project.canonical_path,
      usedAt: undefined, // TODO: This is not available in the shared project model
      createdAt: project.shared_at, // TODO: This is the time the project was shared, not the created time
      owner: project.project_owner
    }
  })

  const notebooks = model.notebooks.map((notebook): ProjectRow => {
    return {
      type: "project",
      id: "notebook: " + notebook.path + "/" + notebook.name,
      workbenches: [JupyterLab], // TODO: hardcoded, is it correct?
      name: notebook.name,
      path: notebook.path,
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
      launch_parameters: session.launch_parameters,
      sessionName: session.display_name,
      path: session.working_dir,
      usedAt: session.last_used,
      createdAt: session.created,
      runtime: session.r_version ? `R ${session.r_version}` : undefined, // TODO: This is just R. This R label can also be improved.
      status: mapSessionToStatus(session),
      projectWorkbenches: project?.workbenches,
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
    path: project.path,
    workbenches: project.workbenches,
    usedAt: project.usedAt,
    createdAt: project.createdAt
  }))

  const rows = [...sessions, ...projectRows.filter((p) => !projectIds.includes(p.id))]

  return { rows, projects: projectRows, sessions }
}
