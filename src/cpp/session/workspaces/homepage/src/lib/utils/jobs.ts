import type { ZodJobStatus } from "../api/schemas"
import type { ZodJob } from "../api/schemas"

export const isJobTerminal = (status: ZodJobStatus): boolean => {
  return status !== "Running" && status !== "Pending"
}

// gets a list of job IDs that have abnormal exits - a timestamp is utilized to gate the
// output list to jobs that have been updated after the given timestamp
//
// this allows us to avoid resending notifications for jobs that have already been dismissed
// but it also allows us to continue accumulating abnormal exits for jobs that have not been
// dismissed yet
export function abnormalExits(jobs: ZodJob[], timestamp = Date.now()): string[] {
  const normalExits = [0, 100, 101, 102, 143]

  return jobs
    .filter((job) => {
      // assume that the job was running if there is no previous job
      // so that we can still get an abnormal exit notification in the current model
      if (typeof job.exitCode === "number" && job.lastUpdateTime >= timestamp && !normalExits.includes(job.exitCode)) {
        return true
      }
      // this is a fallback heuristic when the current job has no exit code -- this happens when
      // the model is updated via the status stream, which doesn't modify the exit code
      // abnormally exited if the terminal status is "Failed"
      // TODO: use the isJobTerminal util function from the other branch
      if (job.lastUpdateTime >= timestamp && job.status === "Failed") {
        return true
      }
      return false
    })
    .sort((a, b) => a.submissionTime - b.submissionTime)
    .map((job) => job.id)
}

export function isJobAudited({ tags }: Pick<ZodJob, "tags">): boolean {
  return tags.includes("pwb-audited-job:true")
}

export function getAuditedJobId({ tags }: Pick<ZodJob, "tags">): string | undefined {
  const auditedTag = tags.find((tag) => tag.startsWith("pwb-audited-job-id:"))
  return auditedTag ? auditedTag.split(":")[1] : undefined
}

// decode Launcher's job IDs to get the platform-native representation.
// see: decodeJobId() in Launcher's Utils.cpp
export function decodeJobId(jobId: string): string {
  try {
    return atob(jobId.replace("-", "/")).split(":")[1]
  } catch {
    return jobId // use the encoded job ID as a fallback
  }
}
