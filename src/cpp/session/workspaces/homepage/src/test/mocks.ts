import { z } from "zod"
import { zodSchemaJob } from "@/lib/api/schemas"

// Mock array of Jobs as returned by the API
export const MOCK_API_JOBS = [
  // Example R job
  {
    id: "job-1",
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
    id: "job-2",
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
    id: "job-3",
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
    id: "job-4",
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
    id: "job-5",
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
    id: "job-6",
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
    id: "job-7",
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

export const MOCK_AUDITED_JOB = {
  id: "f8cda135-53a7-4980-94b1-6fbeb2d59f67",
  cluster: "Local",
  name: "print_repos.R",
  user: "gheld",
  queues: [],
  workingDirectory: "",
  host: "amd",
  status: "Finished",
  pid: 497331,
  exitCode: 0,
  command: "",
  exe: "/usr/lib/R/bin/R",
  stdoutFile: "",
  stderrFile: "",
  stdin:
    '{"config":{"environment":{},"args":["--no-echo","--no-save","--no-restore","-f","~/test_pro4/print_repos.R"]},"context":{"username":"gheld","project":"00000f468a750","id":"9180bf3b"},"executablePath":"/usr/lib/R/bin/R"}',
  args: ["--no-echo", "--no-save", "--no-restore", "-f", "~/test_pro4/print_repos.R"],
  environment: [
    {
      name: "RSTUDIO_WORKBENCH_JOB",
      value: "1"
    },
    {
      name: "RS_SESSION_RPC_COOKIE",
      value:
        "user-id=gheld|Tue%2C%2001%20Jul%202025%2021%3A20%3A15%20GMT|xRbNCj6ldpsDpGOsCr7eJdGx3bdsGHsqhjdGiCd3xOs%3D; path=/; HttpOnly"
    },
    {
      name: "RS_SERVER_ADDRESS",
      value: "http://10.10.30.21"
    },
    {
      name: "PWB_AUDITED_JOB_ID",
      value: "f8cda135-53a7-4980-94b1-6fbeb2d59f67"
    }
  ],
  placementConstraints: [],
  lastUpdateTime: "2025-06-24T21:20:26.316196Z",
  submissionTime: "2025-06-24T21:20:15.414808Z",
  exposedPorts: [],
  mounts: [],
  config: [],
  resourceLimits: [],
  tags: [
    "rstudio-r-script-job:~/test_pro4/print_repos.R",
    "job-runtime-env:R",
    "pwb-audited-job:true",
    "pwb-audited-job-id:f8cda135-53a7-4980-94b1-6fbeb2d59f67"
  ],
  metadata: {},
  resourceProfile: "custom",
  instanceId: "",
  auditing_status: "completed"
}

export const MOCK_AUDITED_JOB_DETAILS = {
  script_output: {
    signing: {
      signature:
        "k+aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaabriceaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa",
      algorithm: "RSA-SHA256",
      verified: true,
      public_key_id: "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa",
      verification_error: ""
    },
    user_defined_data: [
      {
        file_name: "file.txt",
        file_contents: btoa("this is the file contents")
      },
      {
        file_name: "other_file.md",
        file_contents: btoa("_this_ is the file contents\nwith a newline")
      }
    ]
  },
  environment: {
    summary: {
      python_environment: {
        version: "3.10.12",
        packages: [
          {
            name: "numpy",
            version: "1.0.0"
          },
          {
            name: "scipy",
            version: "2.0.0"
          },
          {
            name: "torch",
            version: "3.0.0"
          }
        ]
      },
      r_environment: {
        version: "4.5.0",
        lib_paths: [
          "/home/gheld/R/x86_64-pc-linux-gnu-library/4.5",
          "/usr/local/lib/R/site-library",
          "/usr/lib/R/site-library",
          "/usr/lib/R/library"
        ],
        blas_lib: "/usr/lib/x86_64-linux-gnu/blas/libblas.so.3.10.0",
        lapack_lib: "/usr/lib/x86_64-linux-gnu/lapack/liblapack.so.3.10.0",
        packages: [
          {
            name: "1",
            version: "0.6.37"
          },
          {
            name: "2",
            version: "1.0.4"
          },
          {
            name: "3",
            version: "0.11"
          },
          {
            name: "4",
            version: "2.0.0"
          },
          {
            name: "5",
            version: "1.50"
          }
        ]
      },
      env: [],
      kernel: {
        release: "5.15.0-140-generic",
        version: "#150-Ubuntu SMP Sat Apr 12 06:00:09 UTC 2025",
        architecture: "x86_64"
      },
      os: {
        name: "Ubuntu 22.04.5 LTS",
        vendor: "ubuntu",
        version: "22.04",
        release: "22.04.5",
        architecture: "amd64"
      },
      locale:
        'LANG=\nLANGUAGE=\nLC_CTYPE="POSIX"\nLC_NUMERIC="POSIX"\nLC_TIME="POSIX"\nLC_COLLATE="POSIX"\nLC_MONETARY="POSIX"\nLC_MESSAGES="POSIX"\nLC_PAPER="POSIX"\nLC_NAME="POSIX"\nLC_ADDRESS="POSIX"\nLC_TELEPHONE="POSIX"\nLC_MEASUREMENT="POSIX"\nLC_IDENTIFICATION="POSIX"\nLC_ALL=\n'
    }
  }
}
