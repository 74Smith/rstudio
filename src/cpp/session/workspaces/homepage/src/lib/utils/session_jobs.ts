import type { ZodJob } from "../api/schemas"

export function getJobsForSession(sessionId: string, jobs: ZodJob[]): ZodJob[] {
  return jobs.filter((job) => job.tags.includes(sessionId))
}
