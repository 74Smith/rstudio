import type { ProjectRow, ProjectTableRow, SessionRow } from "./projects_table"

import { JupyterLab, RStudio } from "@/lib/workbenches"
import type { ZodModel } from "@/lib/api/schemas"
import { mapSessionToStatus } from "@/lib/status"
import { getJobsForSession } from "@/lib/utils/session_jobs"
import { isDefined } from "@/lib/utils"
import { decodeJobId } from "@/lib/utils/jobs"
import { diagnostics } from "@/lib/diagnostics"

// Default sort is by usedAt descending. Undefined values come first
const sortData = (a: ProjectTableRow, b: ProjectTableRow) => {
  if (a.usedAt === undefined) {
    return -1
  } else if (b.usedAt === undefined) {
    return 1
  }

  return a.usedAt > b.usedAt ? -1 : a.usedAt < b.usedAt ? 1 : 0
}

type ProjectRowNamed = ProjectRow & { displayName?: string }
export function mergeProjects(source: ProjectRowNamed, alternate: ProjectRowNamed): ProjectRow {
  // indiscriminately combine the two projects to start
  const type = alternate.lastEditor === RStudio ? RStudio : "Extension"
  const result: ProjectRow = {
    ...source,
    ...alternate,
    createdAt: source.createdAt ?? alternate.createdAt,
    ids: new Map([...source.ids.entries(), [type, alternate.id]])
  }

  // merge editors
  const editors = new Set([...source.workbenches, ...alternate.workbenches])
  result.workbenches = Array.from(editors)

  // choose the older of the two timestamps
  // coalescing to MAX_SAFE_INTEGER (and not zero) to handle less than
  //
  // if source=defined and alternate=defined then pick as normal
  // if source=undefined and alternate=defined then source ?? MAX is never < MAX, pick alt
  // if source=defined and alternate=undefined then source is always < MAX, pick source
  // if neither is defined then source ?? MAX is never < alternate ?? MAX, pick alt
  result.createdAt =
    (source.createdAt ?? Number.MAX_SAFE_INTEGER) < (alternate.createdAt ?? Number.MAX_SAFE_INTEGER)
      ? source.createdAt
      : alternate.createdAt

  // pick the last_editor from the more recently used of the two
  if ((source.usedAt ?? 0) > (alternate.usedAt ?? 0)) {
    result.usedAt = source.usedAt
    result.lastEditor = source.lastEditor
  } else {
    result.usedAt = alternate.usedAt
    result.lastEditor = alternate.lastEditor
  }

  // pick older sharedAt
  result.sharedAt =
    (source.sharedAt ?? Number.MAX_SAFE_INTEGER) < (alternate.sharedAt ?? Number.MAX_SAFE_INTEGER)
      ? source.sharedAt
      : alternate.sharedAt

  // pick displayName over name
  // display_name could be an empty string, so make sure that is handled
  result.name = (source.displayName ?? "") || (alternate.displayName ?? "") || source.name || alternate.name

  // pick the owner that isn't "Me"
  if (source.owner && source.owner !== "Me") {
    result.owner = source.owner
  } else if (alternate.owner && alternate.owner !== "Me") {
    result.owner = alternate.owner
  }

  // if one of the two projects is found, merged project must be found
  result.notFound = !!source.notFound && !!alternate.notFound

  // shared projects take precedence
  if (source.shared || alternate.shared) {
    result.shared = true
    result.owner = source.shared ? source.owner : alternate.shared ? alternate.owner : result.owner
  }

  return result
}

export const mapModelToSessions = (
  model: ZodModel
): { rows: ProjectTableRow[]; sessions: SessionRow[]; projects: ProjectRow[] } => {
  const modelProjects = model.projects
    // project path must be truthy and must not be the (aliased) home directory of the current user
    .filter((project) => project.path && project.path !== "~")
    .toSorted((a, b) => (b.created ?? Number.MAX_SAFE_INTEGER) - (a.created ?? Number.MAX_SAFE_INTEGER))
    .map((project): ProjectRowNamed => {
      const type = project.last_editor === RStudio ? RStudio : "Extension"
      return {
        type: "project",
        id: project.id,
        ids: new Map([[type, project.id]]),
        name: project.display_name || project.name || project.path.slice(project.path.lastIndexOf("/") + 1),
        displayName: project.display_name,
        workbenches: project.editors,
        lastEditor: project.last_editor,
        path: project.path,
        usedAt: project.last_used ?? undefined, // coerce to undefined from null
        createdAt: project.created,
        // always show the current user as the project owner if using legacy "Me" value
        owner: project.owner === "Me" ? model.username : project.owner,
        notFound: project.not_found
      }
    })

  const sharedProjects = model.shared_projects
    .toSorted((a, b) => b.shared_at - a.shared_at)
    .map((project): ProjectRow => {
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

  const projectMap = new Map<string, ProjectRow>()
  for (const project of [...modelProjects, ...sharedProjects]) {
    // merge this project into the other project
    const existingProject = projectMap.get(project.path)
    if (existingProject) {
      const merged = mergeProjects(existingProject, project)
      projectMap.set(project.path, merged)
      continue
    }

    const type = project.lastEditor === RStudio ? RStudio : "Extension"
    projectMap.set(project.path, { ...project, ids: new Map([[type, project.id]]) })
  }

  const projectRows = [...projectMap.values()].map((project) => ({
    ...project,
    projectId: project.id
  }))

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
      owner: model.username
    }
  })

  const sessions: SessionRow[] = model.sessions.map((session) => {
    const project =
      projectRows.find((p) => {
        if (session.project) {
          if ([...p.ids.values()].some((id) => id === session.project)) {
            return true
          }
        }
        return p.path === session.project
      }) ?? notebooks.find((p) => p.id === session.project)

    const jobs = getJobsForSession(session.id, model.jobs).sort((a, b) => a.lastUpdateTime - b.lastUpdateTime)

    const latestJob = jobs.at(0)

    const result: SessionRow = {
      id: session.id,
      type: "session",
      url: session.url,
      name: project?.name,
      projectId: project?.id,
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
      projectNotFound: project?.notFound,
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

  const rows = [...sessions, ...projectRows.filter((row) => !projectIds.has(row.id))].sort(sortData)

  diagnostics.log("MODEL_PROCESSING", "Model processed", {
    sessionCount: sessions.length,
    jobIds: model.jobs.map((j) => j.id.slice(-8))
  })

  return { rows, projects: projectRows, sessions }
}

export const projectsTableFn = {
  sortData
}
