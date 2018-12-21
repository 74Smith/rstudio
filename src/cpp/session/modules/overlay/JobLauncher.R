#
# JobLauncher.R
#
# Copyright (C) 2009-18 by RStudio, Inc.
#
# Unless you have received this program directly from RStudio pursuant
# to the terms of a commercial license agreement with RStudio, then
# this program is licensed to you under the terms of version 3 of the
# GNU Affero General Public License. This program is distributed WITHOUT
# ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
# MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
# AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
#
#

# -------------------------------------------------------------
# Helpers
# -------------------------------------------------------------

.rs.addFunction("launcherhelper.fieldnames", function() {
  c("args", "cluster", "command", "config", "container", "environment",
    "exe", "exitCode", "exposedPorts", "host", "id", "lastUpdateTime",
    "mounts", "name", "placementConstraints", "queues", "resourceLimits",
    "status", "statusMessage", "stderrFile", "stdin", "stdoutFile", "submissionTime",
    "tags", "pid", "user", "workingDirectory")
})

.rs.addFunction("launcherhelper.validatefields", function(fields) {
  if (!is.null(fields) && !is.character(fields)) {
    stop("'fields' should be a character vector or NULL")
  }
  if (!is.null(fields) &&
      (sum(fields %in% .rs.launcherhelper.fieldnames()) != length(fields))) {
    stop(paste0("Supported 'fields' are: ",
           paste0(.rs.launcherhelper.fieldnames(), sep="", collapse=", "),
         sep="", collapse=""))
  }
})

.rs.addFunction("launcherhelper.statusnames", function() {
  c("Pending", "Running", "Suspended", "Failed", "Finished", "Killed", "Canceled")
})

.rs.addFunction("launcherhelper.validatestatuses", function(statuses) {
  if (!is.null(statuses) && !is.character(statuses)) {
    stop("'statuses should be a character vector or NULL")
  }
  if (!is.null(statuses) &&
      (sum(statuses %in% .rs.launcherhelper.statusnames()) != length(statuses))) {
    stop(paste0("Supported 'statuses' are: ",
           paste0(.rs.launcherhelper.statusnames(), sep="", collapse=", "),
         sep="", collapse=""))
  }
})

.rs.addFunction("launcherhelper.operations", function() {
  c("suspend", "resume", "stop", "kill", "cancel")
})

.rs.addFunction("launcherhelper.validateoperation", function(operation) {
  if (is.null(operation) || !is.character(operation) || length(operation) != 1 ||
      (!(operation %in% .rs.launcherhelper.operations()))) {
    stop("'operation' must be one of 'suspend', 'resume', 'stop', 'kill', or 'cancel'")
  }
})

.rs.addFunction("launcherhelper.validatejobid", function(jobId) {
  if (is.null(jobId) || !is.character(jobId) || length(jobId) != 1)
    stop("'jobId' must be a single element character vector")
})

.rs.addApiFunction("checkListMemberClass", function(theList, expectedClass) {
  sum(unlist(lapply(theList, function(x) { inherits(x, expectedClass) }))) == length(theList)
})

# -------------------------------------------------------------
# invoke launcher job APIs from R
# -------------------------------------------------------------

.rs.addFunction("launcher.getInfo", function() {
  result <- .Call("rs_invokeServerRpc", "/job_launcher_rpc/get_info", NULL)
  if (result[["result"]] == FALSE) {
    return(NULL)
  }
  result
})

.rs.addFunction("launcher.jobsFeatureAvailable", function() {
   .Call("rs_launcherJobsFeatureAvailable")
})

.rs.addFunction("launcher.getJobs", function(statuses = NULL,
                                             fields = NULL,
                                             includeSessions=FALSE) {
  .rs.launcherhelper.validatefields(fields)
  .rs.launcherhelper.validatestatuses(statuses)

  if (is.null(statuses))
    statuses <- list()
  if (is.null(fields))
    fields <- list()

  args <- list(fields=fields, statuses=statuses)
  result <- .Call("rs_invokeServerRpc", "/job_launcher_rpc/get_jobs", args)
  if (result$result == FALSE) {
    return(NULL)
  }
  jobs <- result[["jobs"]]
  if (includeSessions) {
    jobs
  } else if (length(jobs) > 0) {
    jobs[sapply(jobs, function(x) { !("rstudio-r-session" %in% x$tags)})]
  } else {
    return(list())
  }
})

.rs.addFunction("launcher.getJob", function(jobId) {
  .rs.launcherhelper.validatejobid(jobId)
  result <- .Call("rs_invokeServerRpc", "/job_launcher_rpc/get_job", jobId)
  if (result[["result"]] == FALSE) {
    return(NULL)
  }
  result$job
})

.rs.addFunction("launcher.new_Container",
                function(image, runAsUserId = NULL, runAsGroupId = NULL) {
  structure(list(image=.rs.scalar(image), runAsUserId=.rs.scalar(runAsUserId), runAsGroupId=.rs.scalar(runAsGroupId)),
            class="rs_launcher_container")
})

.rs.addFunction("launcher.new_HostMount",
                function(path, mountPath, readOnly = TRUE) {

  hostMount <- list(path=.rs.scalar(path))
  structure(list(hostMount=.rs.scalar(hostMount), mountPath=.rs.scalar(mountPath), readOnly=.rs.scalar(readOnly)),
            class=c("rs_launcher_hostMount", "rs_launcher_mount"))
})

.rs.addFunction("launcher.new_NfsMount",
                function(host, path, mountPath, readOnly = TRUE) {

  nfsMount <- list(host=.rs.scalar(host), path=.rs.scalar(path))
  structure(list(nfsMount=.rs.scalar(nfsMount), mountPath=.rs.scalar(mountPath), readOnly=.rs.scalar(readOnly)),
            class=c("rs_launcher_nfsMount", "rs_launcher_mount"))
})

.rs.addFunction("launcher.submitJob",
                function(args = NULL,
                         cluster = "Local",
                         command = NULL,
# config
                         container = NULL,
                         environment = NULL,
                         exe = NULL,
                         exposedPorts = NULL,
                         host = NULL,
                         mounts = NULL,
                         name,
# placementConstraints
# queues
# resourceLimits
                         stderrFile = NULL,
                         stdin = NULL,
                         stdoutFile = NULL,
                         tags = NULL,
                         user=Sys.getenv("USER"),
                         workingDirectory = NULL) {

  if (!is.null(environment) &&
      (!is.vector(environment, mode="character") || is.null(names(environment))))
      stop("'environment' must be a named character vector")

  if (!is.null(container)) {
    if (!inherits(container, "rs_launcher_container")) {
      stop("'container' must be of type 'rs_launcher_container'")
    }
    # allow container to be started without a command, or only one of 'command' or 'exe'; implies a container
    # that knows what work to do without being given a command
    if (length(c(command, exe)) > 1) {
      stop("cannot specify both 'command' and 'exe'")
    }
  } else if (length(c(command, exe)) != 1) {
    stop("'command' or 'exe' must be supplied, not both")
  }

  if (!is.null(exposedPorts) && !is.vector(exposedPorts, mode="integer")) {
    stop("'exposedPorts' must be a integer vector")
  }

  if (!is.null(mounts)) {
    if (!.rs.api.checkListMemberClass(mounts, "rs_launcher_mount")) {
      stop("'mounts' must be of class 'rs_launcher_mounts'")
    }
  }

  env <- NULL
  if (!is.null(environment)) {
    for (i in 1:length(environment)) {
      env[[i]] <-.rs.scalarListFromList(list(name=names(environment)[[i]], value=environment[[i]]))
    }
  }

  ports <- lapply(exposedPorts, function(x) .rs.scalarListFromList(list(targetPort=x)))

  args <- list(list(args=args,
                    cluster=.rs.scalar(cluster),
                    command=.rs.scalar(command),
                    container=container,
                    environment=env,
                    exe=.rs.scalar(exe),
                    exposedPorts=ports,
                    host=.rs.scalar(host),
                    mounts=mounts,
                    name=.rs.scalar(name),
                    stderrFile=.rs.scalar(stderrFile),
                    stdin=.rs.scalar(stdin),
                    stdoutFile=.rs.scalar(stdoutFile),
                    tags=tags,
                    user=.rs.scalar(user),
                    workingDirectory=.rs.scalar(workingDirectory)))
  result <- .Call("rs_invokeServerRpc", "/job_launcher_rpc/submit_job", args)
  if (result$result == FALSE) {
    return(NULL)
  }
  result$job$id
})

.rs.addFunction("launcher.controlJob", function(jobId, operation) {
  .rs.launcherhelper.validatejobid(jobId)
  .rs.launcherhelper.validateoperation(operation)
  .Call("rs_invokeServerRpc", "/job_launcher_rpc/control_job", c(jobId, operation))
})

.rs.addFunction("launcher.startStatusStream", function(jobId = "*") {
  invisible(.Call("rs_launcherStartStatusStream", jobId))
})

.rs.addFunction("launcher.stopStatusStream", function(jobId = "*") {
  invisible(.Call("rs_launcherStopStatusStream", jobId))
})

.rs.addFunction("launcher.streamOutput", function(jobId, listening) {
  invisible(.Call("rs_launcherStreamOutput", jobId, listening))
})

# -------------------------------------------------------------
# session-related job launcher APIs
# -------------------------------------------------------------

.rs.addFunction("launcher.getSessions", function(statuses = NULL,
                                                 fields = NULL,
                                                 user = Sys.getenv("USER")) {
  .rs.launcherhelper.validatefields(fields)
  .rs.launcherhelper.validatestatuses(statuses)

  result <- .Call("rs_launcherGetSessions", statuses, fields, user)
  if (result$result == FALSE) {
    return(NULL)
  }
  result$sessions
})

.rs.addFunction("launcher.getSessionId", function(jobId) {
  job <- .rs.launcher.getJob(jobId)
  if (is.null(job)) {
    return(NULL)
  }
  line <- grep("^rstudio-r-session-id:", job[["tags"]], value = TRUE)
  substr(line, nchar("rstudio-r-session-id:") + 1, nchar(line))
})

.rs.addFunction("launcher.getSessionResourceUtilization",
                function(sessionId, user = Sys.getenv("USER")) {
  .Call("rs_invokeServerRpc", "/job_launcher_rpc/get_session_resource_utilization", c(sessionId, user))
})

