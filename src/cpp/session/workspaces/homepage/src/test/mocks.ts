import { zodSchemaJob } from "@/lib/api/schemas"
import { z } from "zod"

// Mock array of Jobs as returned by the API
export const MOCK_API_JOBS = [
  // Example R job
  {
    id: "TG9jYWw6MWhKSGU3S0M5eHZhQks4MDMxeVRNdz09", // pragma: allowlist secret
    cluster: "Local",
    name: "sleep.R",
    user: "brice",
    queues: [],
    workingDirectory: "/home/brice/example",
    host: "be8e2f22e808",
    status: "Running",
    command: "",
    exe: "",
    stdoutFile: "",
    stderrFile: "",
    stdin: "",
    args: [],
    environment: [],
    placementConstraints: [],
    lastUpdateTime: "2025-06-12T15:20:44.128965Z",
    submissionTime: "2025-06-12T15:20:44.026911Z",
    exposedPorts: [],
    mounts: [],
    config: [],
    resourceLimits: [],
    tags: ["rstudio-r-script-job:~/sleep.R", "pwb-audited-job:false"],
    metadata: {},
    resourceProfile: "custom",
    instanceId: ""
  },
  // Example audited R job
  {
    id: "TG9jYWw6VnhoMzk0VEdINTRuVjBFbCtPRGVTUT09", // pragma: allowlist secret
    cluster: "Local",
    name: "sleep.R",
    user: "brice",
    queues: [],
    workingDirectory: "",
    host: "be8e2f22e808",
    status: "Finished",
    exitCode: 0,
    command: "",
    exe: "",
    stdoutFile: "",
    stderrFile: "",
    stdin: "",
    args: [],
    environment: [],
    placementConstraints: [],
    lastUpdateTime: "2025-06-12T16:00:19.004314Z",
    submissionTime: "2025-06-12T15:58:18.321194Z",
    exposedPorts: [],
    mounts: [],
    config: [],
    resourceLimits: [],
    tags: [
      "rstudio-r-script-job:~/sleep.R",
      "pwb-audited-job:true",
      "pwb-audited-job-id:654837c2-967d-41ed-8c9c-302314ad95df"
    ],
    metadata: {},
    resourceProfile: "custom",
    instanceId: ""
  },
  // Example Python job
  {
    id: "TG9jYWw6ZEZjemZ6TmQ5NmdPTVBlVTRWcm1Sdz09", // pragma: allowlist secret
    cluster: "Local",
    name: "sleep",
    user: "brice",
    queues: [],
    workingDirectory: "/home/brice/example",
    container: {
      image: ""
    },
    host: "be8e2f22e808",
    status: "Finished",
    exitCode: 0,
    command: "",
    exe: "",
    stdoutFile: "",
    stderrFile: "",
    stdin: "",
    args: [],
    environment: [],
    placementConstraints: [],
    lastUpdateTime: "2025-06-12T15:32:41.468123Z",
    submissionTime: "2025-06-12T15:32:38.444427Z",
    exposedPorts: [],
    mounts: [],
    config: [],
    resourceLimits: [],
    tags: ["pwb-audited-job:false"],
    metadata: {},
    resourceProfile: "custom",
    instanceId: ""
  },
  // Positron
  {
    id: "TG9jYWw6Y0lYcy1TWndWR2RFUmR4Z0wtRGt0QT09",
    cluster: "Local",
    name: "Session 5a7766ae9dc1b102cc0fd (brice) - Positron Pro Session",
    user: "brice",
    queues: [],
    workingDirectory: "/home/brice",
    host: "be8e2f22e808",
    status: "Finished",
    exitCode: 143,
    command: "",
    exe: "",
    stdoutFile: "",
    stderrFile: "",
    stdin: "",
    args: [],
    environment: [],
    placementConstraints: [],
    lastUpdateTime: "2025-06-11T15:16:43.760077Z",
    submissionTime: "2025-06-11T15:04:37.433306Z",
    exposedPorts: [],
    mounts: [],
    config: [],
    resourceLimits: [],
    tags: [
      "5a7766ae9dc1b102cc0fd", // pragma: allowlist secret
      "5a7766ae9dc1b", // pragma: allowlist secret
      "102cc0fd",
      "rstudio-r-session",
      "rstudio-r-session-name:Positron Pro Session",
      "rstudio-r-session-id:5a7766ae9dc1b102cc0fd",
      "rstudio-positron-session"
    ],
    metadata: {},
    resourceProfile: "custom",
    instanceId: ""
  },
  // RStudio
  {
    id: "TG9jYWw6MEt6cGUwQzQtQlZIbU9DVWFoN2lhQT09", // pragma: allowlist secret
    cluster: "Local",
    name: "Session 5a776cfc78a31cecf31ad (brice) - RStudio Pro Session",
    user: "brice",
    queues: [],
    workingDirectory: "/home/brice",
    host: "be8e2f22e808",
    status: "Finished",
    exitCode: 0,
    command: "",
    exe: "",
    stdoutFile: "",
    stderrFile: "",
    stdin: "",
    args: [],
    environment: [],
    placementConstraints: [],
    lastUpdateTime: "2025-06-11T15:16:43.818115Z",
    submissionTime: "2025-06-11T15:06:02.815959Z",
    exposedPorts: [],
    mounts: [],
    config: [],
    resourceLimits: [],
    tags: [
      "5a776cfc78a31cecf31ad", // pragma: allowlist secret
      "5a776cfc78a31", // pragma: allowlist secret
      "cecf31ad",
      "rstudio-r-session",
      "rstudio-r-session-name:RStudio Pro Session",
      "rstudio-r-session-id:5a776cfc78a31cecf31ad",
      "rstudio-r-session"
    ],
    metadata: {},
    resourceProfile: "custom",
    instanceId: ""
  },
  // VS Code example
  {
    id: "TG9jYWw6aUV0ZjJXQkhnR1hkMnQwV1hhSEcxdz09", // pragma: allowlist secret
    cluster: "Local",
    name: "Session 5a7763c9ab5a71323c215 (brice) - VS Code Session",
    user: "brice",
    queues: [],
    workingDirectory: "/home/brice",
    host: "be8e2f22e808",
    status: "Running",
    command: "",
    exe: "",
    stdoutFile: "",
    stderrFile: "",
    stdin: "",
    args: [],
    environment: [],
    placementConstraints: [],
    lastUpdateTime: "2025-06-12T15:51:32.920123Z",
    submissionTime: "2025-06-12T15:51:32.816814Z",
    exposedPorts: [],
    mounts: [],
    config: [],
    resourceLimits: [],
    tags: [
      "5a7763c9ab5a71323c215", // pragma: allowlist secret
      "5a7763c9ab5a7",
      "1323c215",
      "rstudio-r-session",
      "rstudio-r-session-name:VS Code Session",
      "rstudio-r-session-id:5a7763c9ab5a71323c215",
      "rstudio-vscode-session"
    ],
    metadata: {},
    resourceProfile: "custom",
    instanceId: ""
  },
  // JupyterLab session example
  {
    id: "TG9jYWw6RVE5QStHc1BtQlJuVndsNk53TG1MQT09", // pragma: allowlist secret
    cluster: "Local",
    name: "Session 5a77621f2ed72b65a5582 (brice) - JupyterLab Session",
    user: "brice",
    queues: [],
    workingDirectory: "/home/brice",
    host: "be8e2f22e808",
    status: "Running",
    command: "",
    exe: "",
    stdoutFile: "",
    stderrFile: "",
    stdin: "",
    args: [],
    environment: [],
    placementConstraints: [],
    lastUpdateTime: "2025-06-12T15:51:40.655377Z",
    submissionTime: "2025-06-12T15:51:40.553318Z",
    exposedPorts: [],
    mounts: [],
    config: [],
    resourceLimits: [],
    tags: [
      "5a77621f2ed72b65a5582", // pragma: allowlist secret
      "5a77621f2ed72",
      "b65a5582",
      "rstudio-r-session",
      "rstudio-r-session-name:JupyterLab Session",
      "rstudio-r-session-id:5a77621f2ed72b65a5582",
      "rstudio-jupyter-session"
    ],
    metadata: {},
    resourceProfile: "custom",
    instanceId: ""
  }
]

export const MOCK_JOBS = z.array(zodSchemaJob).parse(MOCK_API_JOBS)
