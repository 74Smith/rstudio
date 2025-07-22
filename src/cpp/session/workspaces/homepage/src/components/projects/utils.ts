import type { ProjectRow, ProjectTableRow, SessionRow } from "./projects_table"

import { JupyterLab, RStudio, type Workbench } from "@/lib/workbenches"
import type { ZodModel } from "@/lib/api/schemas"
import { mapSessionToStatus } from "@/lib/status"
import { getJobsForSession } from "@/lib/utils/session_jobs"

// Default sort is by usedAt descending. Undefined values come first
const sortData = (a: ProjectTableRow, b: ProjectTableRow) => {
  if (a.usedAt === undefined) {
    return -1
  } else if (b.usedAt === undefined) {
    return 1
  }

  return a.usedAt > b.usedAt ? -1 : a.usedAt < b.usedAt ? 1 : 0
}

export const mapModelToSessions = (
  model: ZodModel
): { rows: ProjectTableRow[]; sessions: SessionRow[]; projects: ProjectRow[] } => {
  const projects = model.projects.map((project): ProjectRow => {
    return {
      type: "project",
      id: project.id,
      workbenches: project.editors as Workbench[], // TODO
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

    const jobs = getJobsForSession(session.id, model.jobs)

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
      status: mapSessionToStatus(session, jobs),
      statusMessage: session.status_detail,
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

  const rows = [...sessions, ...projectRows.filter((p) => !projectIds.includes(p.id))].sort(sortData)

  return { rows, projects: projectRows, sessions }
}

export const projectsTableFn = {
  sortData
}
