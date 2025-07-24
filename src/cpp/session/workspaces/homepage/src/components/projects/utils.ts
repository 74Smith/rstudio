import type { ProjectRow, ProjectTableRow, SessionRow } from "./projects_table"

import { JupyterLab, RStudio } from "@/lib/workbenches"
import type { ZodModel, ZodRecentProject, ZodRecentProjectMultiId } from "@/lib/api/schemas"
import { mapSessionToStatus } from "@/lib/status"
import { getJobsForSession } from "@/lib/utils/session_jobs"
import { isDefined } from "@/lib/utils"
import { decodeJobId } from "@/lib/utils/jobs"

// Default sort is by usedAt descending. Undefined values come first
const sortData = (a: ProjectTableRow, b: ProjectTableRow) => {
  if (a.usedAt === undefined) {
    return -1
  } else if (b.usedAt === undefined) {
    return 1
  }

  return a.usedAt > b.usedAt ? -1 : a.usedAt < b.usedAt ? 1 : 0
}

export function mergeProjects(source: ZodRecentProjectMultiId, alternate: ZodRecentProject): ZodRecentProjectMultiId {
  // indiscriminately combine the two projects to start
  const type = alternate.last_editor === RStudio ? RStudio : "Extension"
  const result: ZodRecentProjectMultiId = {
    ...alternate,
    ...source,
    ids: new Map([...source.ids.entries(), [type, alternate.id]])
  }

  // merge editors
  const editors = new Set([...source.editors, ...alternate.editors])
  result.editors = Array.from(editors)

  // choose the older of the two timestamps
  if (source.created && alternate.created) {
    result.created = source.created < alternate.created ? source.created : alternate.created
  }

  // pick the last_editor from the more recently used of the two
  if (source.last_used > alternate.last_used) {
    result.last_used = source.last_used
    result.last_editor = source.last_editor
  } else {
    result.last_used = alternate.last_used
    result.last_editor = alternate.last_editor
  }

  // pick any display name or name
  result.display_name = source.display_name || alternate.display_name || source.name || alternate.name

  // pick the owner that isn't "Me"
  if (source.owner && source.owner !== "Me") {
    result.owner = source.owner
  } else if (alternate.owner && alternate.owner !== "Me") {
    result.owner = alternate.owner
  }

  return result
}

export const mapModelToSessions = (
  model: ZodModel
): { rows: ProjectTableRow[]; sessions: SessionRow[]; projects: ProjectRow[] } => {
  const projectMap = new Map<string, ZodRecentProjectMultiId>()

  for (const project of model.projects) {
    // merge this project into the other project
    const existingProject = projectMap.get(project.path)
    if (existingProject) {
      const merged = mergeProjects(existingProject, project)
      projectMap.set(project.path, merged)
      continue
    }

    const type = project.last_editor === RStudio ? RStudio : "Extension"
    projectMap.set(project.path, { ...project, ids: new Map([[type, project.id]]) })
  }

  const projects = Array.from(projectMap.values()).map((project): ProjectRow => {
    return {
      type: "project",
      id: project.id,
      ids: project.ids,
      name: project.display_name || project.name || project.path.slice(project.path.lastIndexOf("/") + 1),
      workbenches: project.editors,
      lastEditor: project.last_editor,
      path: project.path,
      usedAt: project.last_used,
      createdAt: project.created,
      owner: project.owner
    }
  })

  const sharedProjects = model.shared_projects.map((project): ProjectRow => {
    const sharedAt = project.share_times.find(({ user }) => user === model.username)
    const result: ProjectRow = {
      type: "project",
      id: project.project_id,
      ids: new Map([[RStudio, project.project_id]]),
      workbenches: [RStudio], // TODO: hardcoded, is it correct?
      lastEditor: RStudio,
      name: project.project_dir.slice(project.project_dir.lastIndexOf("/") + 1),
      path: project.project_dir,
      usedAt: undefined, // TODO: This is not available in the shared project model
      createdAt: project.shared_at, // TODO: This is the time the project was shared, not the created time
      owner: project.project_owner,
      shared: true
    }
    if (sharedAt) {
      result.sharedAt = sharedAt.time
    }
    return result
  })

  const notebooks = model.notebooks.map((notebook): ProjectRow => {
    return {
      type: "project",
      id: "notebook: " + notebook.path + "/" + notebook.name,
      ids: new Map([[JupyterLab, "notebook: " + notebook.path + "/" + notebook.name]]),
      workbenches: [JupyterLab], // TODO: hardcoded, is it correct?
      lastEditor: JupyterLab,
      name: notebook.name,
      path: notebook.path,
      usedAt: notebook.last_used,
      createdAt: undefined,
      owner: "Me"
    }
  })

  const sessions: SessionRow[] = model.sessions.map((session) => {
    const project =
      projects.find((p) => {
        if (session.project) {
          if ([...p.ids.values()].some((id) => id === session.project)) {
            return true
          }
        }
        return p.path === session.project
      }) ??
      sharedProjects.find((p) => p.id === session.project) ??
      notebooks.find((p) => p.id === session.project)

    const jobs = getJobsForSession(session.id, model.jobs).sort((a, b) => a.lastUpdateTime - b.lastUpdateTime)

    const latestJob = jobs.at(0)

    const result: SessionRow = {
      id: session.id,
      type: "session",
      url: session.url,
      name: project?.name,
      projectId: project?.id ?? session.project,
      launch_parameters: session.launch_parameters,
      sessionName: session.display_name,
      path: session.working_dir,
      usedAt: session.last_used,
      createdAt: session.created,
      runtime: session.r_version ? `R ${session.r_version}` : undefined, // TODO: This is just R. This R label can also be improved.
      status: mapSessionToStatus(session, jobs),
      statusMessage: session.status_detail,
      projectWorkbenches: project?.workbenches,
      projectLastEditor: project?.lastEditor,
      workbench: session.workbench,
      owner: project?.owner,
      shared: project?.shared,
      sharedAt: project?.sharedAt
    }
    if (latestJob) {
      result.latestJob = {
        queue: latestJob.queues[0],
        image: latestJob.container?.image,
        host: latestJob.host,
        cluster: latestJob.cluster,
        id: decodeJobId(latestJob.id),
        profile: latestJob.resourceProfile
      }
    }
    return result
  })

  const projectIds = new Set(sessions.map((s) => s.projectId).filter(isDefined))
  const projectRows: ProjectRow[] = [...projects, ...sharedProjects, ...notebooks].map((project) => ({
    type: "project",
    id: project.id,
    ids: project.ids,
    name: project.name,
    owner: project.owner,
    path: project.path,
    workbenches: project.workbenches,
    lastEditor: project.lastEditor,
    usedAt: project.usedAt,
    createdAt: project.createdAt,
    shared: project.shared,
    sharedAt: project.sharedAt
  }))

  const rows = [...sessions, ...projectRows.filter((row) => !projectIds.has(row.id))].sort(sortData)

  return { rows, projects: projectRows, sessions }
}

export const projectsTableFn = {
  sortData
}
