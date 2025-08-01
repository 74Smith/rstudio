import { describe, expect, test } from "vitest"
import type { ZodJob } from "../api/schemas"
import { getJobsForSession } from "./session_jobs"

const mockJobs = (): ZodJob[] => [
  {
    args: [],
    status: "Finished",
    command: "",
    cluster: "",
    exe: "",
    host: "",
    id: "1",
    lastUpdateTime: 0,
    name: "",
    queues: [],
    stdin: "",
    submissionTime: 0,
    tags: ["session1"],
    user: "",
    workingDirectory: "",
    placementConstraints: [],
    resourceLimits: []
  },
  {
    args: [],
    status: "Canceled",
    command: "",
    cluster: "",
    exe: "",
    host: "",
    id: "2",
    lastUpdateTime: 0,
    name: "",
    queues: [],
    stdin: "",
    submissionTime: 0,
    tags: ["session1"],
    user: "",
    workingDirectory: "",
    placementConstraints: [],
    resourceLimits: []
  },
  {
    args: [],
    status: "Finished",
    command: "",
    cluster: "",
    exe: "",
    host: "",
    id: "3",
    lastUpdateTime: 0,
    name: "",
    queues: [],
    stdin: "",
    submissionTime: 0,
    tags: ["session2"],
    user: "",
    workingDirectory: "",
    placementConstraints: [],
    resourceLimits: []
  }
]

describe("get jobs for session", () => {
  test("returns empty array when no jobs match session", () => {
    expect(getJobsForSession("session3", mockJobs())).toEqual([])
  })
  test("returns single item match", () => {
    expect(getJobsForSession("session2", mockJobs())).toMatchObject([
      {
        id: "3",
        tags: ["session2"]
      }
    ])
  })
  test("returns multiple item match", () => {
    expect(getJobsForSession("session1", mockJobs())).toMatchObject([
      {
        id: "1",
        tags: ["session1"]
      },
      {
        id: "2",
        tags: ["session1"]
      }
    ])
  })
})
