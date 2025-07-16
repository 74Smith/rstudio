/*
 * SandboxMain.cpp
 *
 * Copyright (C) 2022 by RStudio, PBC
 *
 * This program implements a sandboxing mechanism similar to the
 * SELinux sandbox (http://linux.die.net/man/8/sandbox) but without
 * any use (and consequent restrictiveness) of SELinux. The goal
 * is to prevent programs of a certain class run under an identical
 * user identity from reading or writing the files of other programs
 * of the same class. This is accomplished as follows:
 *
 * (1) After starting, the unmount (http://linux.die.net/man/8/umount)
 * function is called with CLONE_NEWNS to give the process it's own
 * filesystem namespace. This means that subsequent mount operations
 * are *private* to this process and are not seen by othe processes.
 *
 * (2) A series of bind mount operations (as specifed on the command
 * line using the --mount (or -M) command are performed. The format
 * for mounts is e.g. "-M /foo:/bar". As a result of the unmount with
 * CLONE_NEWNS, these mount operations are private to this process.
 *
 * The process will automatically change it's working directory to the value
 * of the -W command-line option or '/' if -W is not provided.
 *
 */

#include "SandboxOptions.hpp"

#include <fcntl.h>
#include <pwd.h>
#include <sched.h>
#include <signal.h>
#include <stdio.h>
#include <sys/eventfd.h>
#include <sys/mount.h>
#include <sys/prctl.h>
#include <sys/types.h>
#include <sys/wait.h>

#include <iostream>
#include <vector>

#include <boost/bind/bind.hpp>
#include <boost/foreach.hpp>

#include <core/Log.hpp>
#include <shared_core/Error.hpp>
#include <shared_core/FilePath.hpp>
#include <shared_core/SafeConvert.hpp>
#include <core/ProgramStatus.hpp>

#include <core/system/ProcessArgs.hpp>
#include <core/system/PosixSystem.hpp>
#include <core/system/PosixGroup.hpp>
#include <core/system/Process.hpp>
#include <server_core/system/PAMSession.hpp>
#include <core/system/System.hpp>
#include <core/system/Resources.hpp>
#include <core/StringUtils.hpp>

#include <core/r_util/RSessionLaunchProfile.hpp>

// imports
using namespace rstudio::core;
using namespace boost::system::errc;

using rstudio::core::system::PAMSession;

// forward declarations
Error bindMount(const rstudio::sandbox::Mount& mount);
Error mapProcUsersGroups(pid_t pid);
Error sendSync(int syncfd);
Error waitForSync(int syncfd);
Error waitForChild(int pid);
Error restoreThenPermanentlyDropPriv(const std::string& username, const std::string& groupname);
Error restoreThenPermanentlyDropPrivInUserNamespace(const std::string& username, const std::string& groupname);

namespace { // anonymous namespace

// pipe handle indexes
const int kPipeRead = 0;
const int kPipeWrite = 1;

// Special exit code indicating failure to establish the PAM session.
const int kAuthFailure = 70;

const uint64_t kPipeSyncValue = 0x06;

// Execute a privileged operation before returning to a specified user.
void executePrivileged(std::string username, std::string groupname, boost::function<void()> func)
{
   Error error = rstudio::core::system::restorePriv();
   if (error)
   {
      LOG_ERROR(error);
   }

   func();

   // The log dir should be owned by the server user, not the sandbox user.
   error = rstudio::core::system::temporarilyDropPriv(username, groupname, false);
   if (error)
   {
      LOG_ERROR(error);
   }
}

// Mark that processes should die when our parent dies.
void setParentDeathSignal()
{
   // Set a bit indicating we want to die when our parent dies.
   //
   // SIGTERM is a softer option, but SIGKILL ensures that user code won't
   // trap & prevent death.
   int res = ::prctl(PR_SET_PDEATHSIG, SIGKILL);
   if (res == -1)
   {
      LOG_ERROR(systemError(errno, ERROR_LOCATION));
   }
}

// Write the provided `contents` to the specified `file`.
// Added for cgroups support below.
Error writeValueToFile(const FilePath& file, const std::string& contents)
{
   // Doing this ourselves vs. using core::writeStringToFile() because doing the open()/write()/close() ourselves gets us the specific
   // error code for that operation. Especially the write() result from the Kernel which helps with debugging cgroups.
   auto fd = ::open(file.getAbsolutePath().c_str(), O_RDWR | O_CLOEXEC | O_SYNC);
   if (fd < 0)
   {
      return systemError(errno, "Failed to open file " + file.getAbsolutePath(), ERROR_LOCATION);
   }

   auto written = ::write(fd, contents.c_str(), contents.size());
   if (written < 0)
   {
      auto retVal = ::close(fd);
      if (retVal < 0)
      {
         // An error occurred while closing the file, but we already have an error that's more significant to return.
         LOG_ERROR(systemError(errno, "Failed to close file " + file.getAbsolutePath(), ERROR_LOCATION));
      }
      return systemError(
         errno, "Failed to write to file " + file.getAbsolutePath() + " string " + contents, ERROR_LOCATION);
   }

   if (static_cast<size_t>(written) != contents.size())
   {
      auto retVal = ::close(fd);
      if (retVal < 0)
      {
         // An error occurred while closing the file, but we already have an error that's more significant to return.
         LOG_ERROR(systemError(errno, "Failed to close file " + file.getAbsolutePath(), ERROR_LOCATION));
      }

      return systemError(errno,
                           "Failed to write all data to file " + file.getAbsolutePath() + " string " + contents,
                           ERROR_LOCATION);
   }

   if (::close(fd) < 0)
   {
      return systemError(errno, "Failed to close file " + file.getAbsolutePath(), ERROR_LOCATION);
   }

   return Success();
}

Error setSystemProcessLimits(rstudio::sandbox::Options& options)
{
   const std::string& cpuLimitStr = options.cpuLimit();
   const std::string& memoryLimitStr = options.memoryLimit();

   if (cpuLimitStr.empty() && memoryLimitStr.empty())
      return Success();

   uid_t uid = ::geteuid();

   // Apply the limits after PAM session was started with privs, in case it created a cgroup
   // for the user. If the Job Launcher's enable-cgroups=1, it may have already set these
   // same values when it created the cgroup.

   Error error = rstudio::core::system::restorePriv();
   if (error)
      return error;

   if (!cpuLimitStr.empty())
   {
      double cpuLimit = safe_convert::stringTo<double>(cpuLimitStr, -1);
      if (cpuLimit < 0.00001)
      {
         LOG_DEBUG_MESSAGE("Ignoring invalid cpu limit: " + cpuLimitStr);
      }
      else
      {
         rstudio::core::system::MemoryProvider provider;
         error = rstudio::core::system::setProcessCpuLimit(cpuLimit, uid, &provider);
         if (error)
            LOG_DEBUG_MESSAGE("Failed to set process cpu limit: " + error.asString());
      }
   }

   if (!memoryLimitStr.empty())
   {
      size_t colonPos = memoryLimitStr.find(':');
      uint64_t memHigh;
      uint64_t memMax;
      if (colonPos == std::string::npos)
      {
         memHigh = safe_convert::stringTo<uint64_t>(memoryLimitStr, 0);
         memMax = memHigh + memHigh * 0.2;
      }
      else
      {
         memHigh = safe_convert::stringTo<uint64_t>(memoryLimitStr.substr(0, colonPos), 0);
         memMax = safe_convert::stringTo<uint64_t>(memoryLimitStr.substr(colonPos + 1), 0);
      }
      if (memHigh == 0 || memMax == 0)
         LOG_DEBUG_MESSAGE("Ignoring invalid memory limits: " + memoryLimitStr);
      else
      {
         rstudio::core::system::MemoryProvider provider;
         // convert from mb to kb
         error = rstudio::core::system::setProcessMemoryLimit(memHigh * 1024, memMax * 1024, uid, &provider);
         if (error)
            LOG_DEBUG_MESSAGE("Error trying to set system process memory limit: " + error.asString());
      }
   }

   error = rstudio::core::system::temporarilyDropPriv(options.username(), options.groupname(), false);
   if (error)
      return error;

   return Success();
}

} // anonymous name space

int main(int argc, char * const argv[])
{
   try
   {
      // initialize log. no config reload, since that starts a thread, and threads cause
      // unshare(CLONE_NEWUSER) calls to err.
      rstudio::core::log::setProgramId("rsandbox");
      rstudio::core::system::initializeStderrLog("rsandbox", rstudio::core::log::LogLevel::WARN, false);

      // read options
      rstudio::sandbox::Options& options = rstudio::sandbox::options();
      ProgramStatus status = options.read(argc, argv);
      if (status.exit())
      {
         return status.exitCode();
      }

      bool privilegedUser = false;
      if (rstudio::core::system::effectiveUserIsRoot())
      {
         privilegedUser = true;

      }
      else if (rstudio::core::system::realUserIsRoot())
      {
         privilegedUser = true;

         // restore effective root privilege
         Error error = rstudio::core::system::restoreRoot();
         if (error)
         {
            return rstudio::core::system::exitFailure(error, ERROR_LOCATION);
         }
      }

      if (!rstudio::core::system::effectiveUserIsRoot() && !options.unprivileged())
      {
         // must have priv to run if not running in unprivileged mode
         Error error = systemError(permission_denied, ERROR_LOCATION);
         return rstudio::core::system::exitFailure(error, ERROR_LOCATION);
      }

      // only change namespacing/bind mounts if we are not running in "unprivileged" mode
      // unprivileged mode is used when running in systems where we do not have certain system capabilities,
      // most notable while running in a docker container - in that case, these methods would fail
      // in most cases, they are not needed, so this flag lets us skip them if desired
      if (!options.unprivileged())
      {
         // unshare filesystem namespace (makes subsequent mounts process private)
         int res = ::unshare(CLONE_NEWNS);
         if (res == -1)
         {
            Error error = systemError(errno, ERROR_LOCATION);
            return rstudio::core::system::exitFailure(error, ERROR_LOCATION);
         }

         // If there are mounts that are MS_SHARED, then mount operations we make
         // in this process can affect the global mount namespace, despite having
         // called unshare(CLONE_NEWNS). Using MS_SLAVE|MS_REC ensures that we
         // don't propagate namespace changes back to the parent. See this URL
         // for more information about the four different mount types:
         // https://access.redhat.com/documentation/en-US/Red_Hat_Enterprise_Linux/6/html/Storage_Administration_Guide/sect-Using_the_mount_Command-Mounting-Bind.html
         // From the command line, you can cat /proc/self/mountinfo to see if any
         // mounts are shared.
         if (mount("none", "/", NULL, MS_SLAVE | MS_REC , NULL) < 0)
         {
            Error error = systemError(errno, ERROR_LOCATION);
            return rstudio::core::system::exitFailure(error, ERROR_LOCATION);
         }

         // perform the mounts
         BOOST_FOREACH(const rstudio::sandbox::Mount& mount, options.mounts())
         {
            Error error = bindMount(mount);
            if (error)
            {
               return rstudio::core::system::exitFailure(error, ERROR_LOCATION);
            }
         }
      }

      // set USER environment variables
      rstudio::core::system::setenv("USER", options.username());
      rstudio::core::system::setenv("USERNAME", options.username());
      rstudio::core::system::setenv("LOGNAME", options.username());

      // restrict core dumps and ptrace
      Error error = rstudio::core::system::restrictCoreDumps();
      if (error)
      {
         return rstudio::core::system::exitFailure(error, ERROR_LOCATION);
      }

      // If requested move ourselves to a specified cgroup.
      // We need to do this before we drop privileges, else we can't open the necessary files for writing.
      if (!options.cgroup().empty()) {
         // Verify the cgroup itself exists.
         auto cgroupPath = FilePath(options.cgroup());
         if (!cgroupPath.exists())
         {
            auto error = systemError(no_such_file_or_directory, "cgroup " + options.cgroup() + " does not exist or cannot be accessed", ERROR_LOCATION);
            return system::exitFailure(error, ERROR_LOCATION);
         }

         // Complete the path to the pseudofile (cgroup.procs) we need to write our PID to.
         auto cgroupProcsPath = cgroupPath.completeChildPath("cgroup.procs");

         // Get our PID.
         pid_t pid = ::getpid();

         // Move to the target cgroup by writing our pid to the "cgroup.procs" file in the destination group.
         auto err = writeValueToFile(cgroupProcsPath, std::to_string(pid));
         if (err)
         {
            // Add some additional context to the error message to aid in debugging in the field.
            auto uid = ::getuid();
            auto euid = ::geteuid();
            FileMode mode;
            cgroupProcsPath.getFileMode(mode);

            err.addOrUpdateProperty("uid", std::to_string(uid));
            err.addOrUpdateProperty("euid", std::to_string(euid));
            err.addOrUpdateProperty("mode", std::to_string(static_cast<int>(mode)));
            return system::exitFailure(err, ERROR_LOCATION);
         }
      }

      // drop privilege
      if (rstudio::core::system::effectiveUserIsRoot())
      {
         error = rstudio::core::system::temporarilyDropPriv(options.username(), options.groupname(), false);
         if (error)
         {
            return rstudio::core::system::exitFailure(error, ERROR_LOCATION);
         }
      }

      // determine if we need to set a working directory, defaulting to '/'
      FilePath workingDir = options.workingDir();
      if (workingDir.isEmpty())
      {
         workingDir = FilePath("/");
      }

      // set working directory if necessary
      if (!workingDir.isEmpty())
      {
         Error error = workingDir.makeCurrentPath();
         if (error)
         {
            return rstudio::core::system::exitFailure(error, ERROR_LOCATION);
         }
      }

      // read standard input
      std::string input = string_utils::consumeStdin(string_utils::StdinMultiLine);

      // parse input to json object
      json::Value inputJsonValue;
      if (inputJsonValue.parse(input))
      {
         LOG_ERROR_MESSAGE("Unable to parse input: " + input);
         return EXIT_FAILURE;
      }
      if (!inputJsonValue.isObject())
      {
         LOG_ERROR_MESSAGE("Input json was not a json object: " + input);
         return EXIT_FAILURE;
      }

      // convert json to launch profile
      const json::Object& inputJson = inputJsonValue.getObject();
      r_util::SessionLaunchProfile profile =
         r_util::sessionLaunchProfileFromJson(inputJson);

      // Username is specified both in the launch profile and on the
      // command-line. Maybe a little confusing.

      // initiate a PAM session. intentionally not closed on destruct.
      PAMSession pamSession(options.pamProfile(),
                            false,
                            false,
                            options.pamRequirePasswordPrompt());
      if (!options.pamProfile().empty())
      {
         // login (assume priv first)
         executePrivileged(options.username(),
                           options.groupname(),
                           boost::bind(&PAMSession::login, &pamSession,
                                       profile.context.username, profile.password));
         if (pamSession.status() != PAM_SUCCESS)
         {
            return kAuthFailure;
         }

         // append PAM environment to config
         const rstudio::core::system::Options& pamEnv = pamSession.environment();
         for (rstudio::core::system::Options::const_iterator
                 it = pamEnv.begin();
              it != pamEnv.end();
              ++it)
         {
            rstudio::core::system::setenv(&profile.config.environment,
                                          it->first,
                                          it->second);
         }
      }

      // After the PAM session in case pam_systemd creates a cgroup
      if (privilegedUser)
         setSystemProcessLimits(options);

      // append global environment where not overridden
      rstudio::core::system::Options globalEnv;
      rstudio::core::system::environment(&globalEnv);
      for (rstudio::core::system::Options::const_iterator it = globalEnv.begin();
           it != globalEnv.end();
           it++)
      {
         if(rstudio::core::system::getenv(
               profile.config.environment,
               it->first) == std::string())
         {
            rstudio::core::system::setenv(&profile.config.environment,
                                          it->first,
                                          it->second);
         }
      }

      // permanently switch to our target user as we prepare to run the target command and pipe its
      // STDIN via a child process.
      if (privilegedUser)
      {
         if (!options.userns())
         {
            error = restoreThenPermanentlyDropPriv(options.username(), options.groupname());
            if (error)
            {
               return rstudio::core::system::exitFailure(error, ERROR_LOCATION);
            }
         }
         else
         {
            error = restoreThenPermanentlyDropPrivInUserNamespace(options.username(), options.groupname());
            if (error)
            {
               return rstudio::core::system::exitFailure(error, ERROR_LOCATION);
            }
         }
      }

      // A bit of process dancing so THIS process ends up being the one
      // running our sandboxed command and still receiving the STDIN contained
      // in the profile that we _just_ received on STDIN.
      //
      // We first create a pipe that this nested STDIN passes over. A new
      // child process WRITES to that STDIN pipe while we READ from that STDIN
      // pipe (and this is the STDIN used by the sandboxed process after
      // exec).
      //
      // Since we execvp, we consume this process as our own.

      pid_t pid = 0;
      int fdInput[2] = {0,0};
      error = rstudio::core::system::posix::posixCall<int>(boost::bind(::pipe, fdInput), ERROR_LOCATION);
      if (error)
      {
         return rstudio::core::system::exitFailure(error, ERROR_LOCATION);
      }

      error = rstudio::core::system::posix::posixCall<pid_t>(::fork, ERROR_LOCATION, &pid);
      if (error)
      {
         return rstudio::core::system::exitFailure(error, ERROR_LOCATION);
      }

      // After forking, configure process death for both the parent and child.
      setParentDeathSignal();

      if (pid==0)
      {
         // Child. Write STDIN for our parent to STDOUT.

         rstudio::core::system::safePosixCall<int>(boost::bind(::close, fdInput[kPipeRead]), ERROR_LOCATION);
         rstudio::core::system::safePosixCall<int>(boost::bind(::dup2, fdInput[kPipeWrite], STDOUT_FILENO),
                                                   ERROR_LOCATION);
         std::cout << profile.config.stdInput;
         std::cout.flush();

      }
      else
      {
         // Parent. Launch the target command via exec*(), replacing this process with the target.

         // STDIN comes from the STDOUT of our child.
         rstudio::core::system::safePosixCall<int>(boost::bind(::close, fdInput[kPipeWrite]), ERROR_LOCATION);
         rstudio::core::system::safePosixCall<int>(boost::bind(::dup2, fdInput[kPipeRead], STDIN_FILENO),
                                                   ERROR_LOCATION);

         // We obtain our embedded command from the remainder of our command-line
         // and ignore what might be specified in the launch profile.
         //
         // The launch profile does not preserve positional arguments.
         //
         // Standard input for this process comes from the launch profile.

         // configure the soft resource limits from the profile after having dropped privs
         // Note: if needed, we could support privileged limits as well by making this call earlier.
         rstudio::core::system::setProcessLimits(profile.config.limits);


         // Unroll environment config
         rstudio::core::system::ProcessArgs *environment;
         std::vector<std::string> env;
         for(rstudio::core::system::Options::const_iterator it = profile.config.environment.begin();
             it != profile.config.environment.end();
             it++)
         {
            env.push_back(it->first + "=" + it->second);
         }
         environment = new rstudio::core::system::ProcessArgs(env);

         rstudio::core::system::ProcessArgs processArgs(options.commandArgs());
         int res = ::execvpe(options.command().c_str(), processArgs.args(), environment->args());
         if (res == -1)
         {
            Error error = systemError(errno, ERROR_LOCATION);
            return rstudio::core::system::exitFailure(error, ERROR_LOCATION);
         }
      }

      return EXIT_SUCCESS;
   }
   CATCH_UNEXPECTED_EXCEPTION

      // if we got this far we had an unexpected exception
      return EXIT_FAILURE;
}

// Called when we are currently an unprivileged user with a saved (privileged) set-user-id.
// Momentarily switch to the privileged user before permanently switching to the target user and
// group.
//
// Subsequent attempts to re-escalate privileges will fail. This action happens immediately before
// calling fork(2) (to handle STDIN) and execvpe(2) (to run the target command). Both of these
// actions MUST run as the unprivileged user with no chance of re-escalation.
Error restoreThenPermanentlyDropPriv(const std::string& username, const std::string& groupname)
{
   Error error;
   error = rstudio::core::system::restorePriv();
   if (error)
   {
      return Error(permission_denied, error, ERROR_LOCATION);
   }
   error = rstudio::core::system::permanentlyDropPriv(username, groupname);
   if (error)
   {
      return Error(permission_denied, error, ERROR_LOCATION);
   }
   return Success();
}

// Called when we are currently an unprivileged user with a saved (privileged) set-user-id. Switch
// to the privileged user and perform a little dance to permanently switch to the unprivileged user
// and create a user namespace that maps all uid:gid.
//
// RSANDBOX                      MAPPING-CHILD
//     |
//     |
// restorePriv
// fork()
//     +-----------------------------+
//     |                             |
// permanentlyDropPriv()         waitForSync(syncfd)
// unshare(NEWUSER)                  |
// sendSync(syncfd)                  |
// waitForChild(syncpid)             |
//     |                         mapProcUsersGroups(ppid)
//     |                         exit(0)
//     |
// fork(2) + execvpe(2)
//
// The MAPPING-CHILD process must run as the privileged user in order to map all uid:gid by
// modifying the /proc/[PID]/* files. If this mapping is performed by the unprivileged user, only
// the current uid:gid can be mapped into the container.
//
// Requires CAP_SYS_ADMIN. See user_namespaces(2).
Error restoreThenPermanentlyDropPrivInUserNamespace(const std::string& username, const std::string& groupname)
{
   Error error;
   error = rstudio::core::system::restorePriv();
   if (error)
   {
      return Error(permission_denied, error, ERROR_LOCATION);
   }

   int syncfd = ::eventfd(0, 0);
   if (syncfd < 0)
   {
      return systemError(errno, ERROR_LOCATION);
   }

   pid_t ppid = getpid();
   pid_t syncpid = fork();
   if (syncpid < 0)
   {
      return systemError(errno, ERROR_LOCATION);
   }
   else if (syncpid == 0)
   {
      // child; make sure it dies should the parent die.
      setParentDeathSignal();

      error = waitForSync(syncfd);
      if (error)
      {
         LOG_ERROR(error);
         ::exit(EXIT_FAILURE);
      }

      error = mapProcUsersGroups(ppid);
      if (error)
      {
         LOG_ERROR(error);
         ::exit(EXIT_FAILURE);
      }

      // Child program exits.
      ::exit(EXIT_SUCCESS);
   }

   // only the parent reaches here. (process that will drop privs and create namespace)

   error = rstudio::core::system::permanentlyDropPriv(username, groupname);
   if (error)
   {
      return Error(permission_denied, error, ERROR_LOCATION);
   }

   if (::unshare(CLONE_NEWUSER) == -1)
   {
      return systemError(errno, ERROR_LOCATION);
   }

   // Indicate that the privileged forked child should update our uid and gid maps, then
   // wait for the writes to complete.
   error = sendSync(syncfd);
   if (error)
   {
      return Error(permission_denied, error, ERROR_LOCATION);
   }
   close(syncfd);
   error = waitForChild(syncpid);
   if (error)
   {
      return Error(permission_denied, error, ERROR_LOCATION);
   }

   return Success();
}


// partial-second sleeping.
//
// may return before the full duration elapses upon signal interrupt; see nanosleep(2).
static inline int nsleep(long nsec)
{
   struct timespec waittime = {
      .tv_sec   =  0,
      .tv_nsec  = nsec
   };
   return nanosleep(&waittime, NULL);
}

// convert ms to ns; helper for callers to nsleep
#define MILLISECONDS(n) ((n) * 1000 * 1000)

// Send the kPipeSyncValue to the file descriptor fd
Error sendSync(int fd)
{
   uint64_t ch = kPipeSyncValue;
   int tries = 0;

   while (tries++ < 5)
   {
      ssize_t bytesWritten = ::write(fd, &ch, sizeof(ch));
      if (bytesWritten < 0)
      {
         if (errno == EINTR)
         {
            nsleep(MILLISECONDS(250));
            continue; // retry
         }
         return systemError(errno, ERROR_LOCATION);
      }
      if (bytesWritten != sizeof(ch))
      {
         // incomplete write. should we keep writing?
         return systemError(bad_message, ERROR_LOCATION);
      }
      // successfully wrote the entire sync value.
      return Success();
   }
   // unable to write after a number of retries.
   return systemError(bad_message, ERROR_LOCATION);
}

// Read from the file descriptor fd and confirm that kPipeSyncValue is received
Error waitForSync(int fd)
{
   uint64_t ch = 0;
   int tries = 0;

   while (tries++ < 5)
   {
      ssize_t bytesRead = ::read(fd, &ch, sizeof(ch));
      if (bytesRead < 0)
      {
         if (errno == EINTR)
         {
            nsleep(MILLISECONDS(250));
            continue; // retry
         }
         return systemError(errno, ERROR_LOCATION);
      }
      if (bytesRead != sizeof(ch))
      {
         // incomplete read. should we keep reading?
         return systemError(bad_message, ERROR_LOCATION);
      }
      else if (ch != kPipeSyncValue)
      {
         return systemError(bad_message, ERROR_LOCATION);
      }
      // successfully read the sync value.
      return Success();
   }
   return systemError(bad_message, ERROR_LOCATION);
}

// Wait for child pid to complete; errs if that child is unsuccessful.
Error waitForChild(int pid)
{
   int rc, status;

   do
   {
      rc = ::waitpid(pid, &status, 0);
      if (rc < 0)
      {
         if (errno == EINTR)
         {
            continue;
         }
         return systemError(errno, ERROR_LOCATION);
      }
      if (WIFEXITED(status) && WEXITSTATUS(status) != EXIT_SUCCESS)
      {
         Error error = systemError(protocol_error, ERROR_LOCATION);
         error.addProperty("code", WEXITSTATUS(status));
         return error;
      }
   } while (rc < 0);

   return Success();
}

// Create an error associated with manipulation of /proc/[PID]/XX files. Annotates the returned
// error with the target filename.
Error procError(int err, const char* description, const char* fn, const ErrorLocation loc)
{
   Error error = systemError(err, description, loc);
   error.addProperty("filename", fn);
   return error;
}

// construct a named /proc/[PID]/uid_map (or /proc/[PID]/gid_map) file which maps every uid (gid)
// into the user namespace of [PID].
//
// The "from" user namespace varies depending on the user namespace of this calling function. See
// user_namespace(7) for details.
//
// Currently, mapProcIds is called by a privileged child process created before the parent process
// enters its new user namespace. The "from" user namespace and the user namespace of that child
// process is the original user namespace of the parent process (prior to the construction of its
// new user namespace).
Error mapProcIds(const char *fn)
{
   int fd;
   if ((fd = ::open(fn, O_RDWR)) < 0)
   {
      return procError(errno, "opening /proc id map", fn, ERROR_LOCATION);
   }
   // A value of 4294967295 leaves ((uid_t)-1) unmapped. See user_namespace(7) for details.
   if (::dprintf(fd, "0 0 4294967295\n") < 0)
   {
      return procError(errno, "writing /proc id map", fn, ERROR_LOCATION);
   }
   if (::close(fd) == -1)
   {
      return procError(errno, "closing /proc id map", fn, ERROR_LOCATION);
   }
   return Success();
}

// modify a named /proc/[PID]/setgroups file with "deny", as required by recent versions of Linux.
// See user_namespace(7) for details.
Error setProcSetgroupsDeny(const char *fn)
{
   int fd;
   if ((fd = ::open(fn, O_RDWR)) < 0)
   {
      return procError(errno, "opening setgroups", fn, ERROR_LOCATION);
   }
   if (::dprintf(fd, "deny") < 0)
   {
      return procError(errno, "modifying setgroups", fn, ERROR_LOCATION);
   }
   if (::close(fd) == -1)
   {
      return procError(errno, "closing setgroups", fn, ERROR_LOCATION);
   }
   return Success();
}

// modify the /proc/[PID]/{uid_map, setgroups, gid_map} files to map every uid and gid into the user
// namespace of [PID]. See user_namespace(7) for details about each of these files. See proc(5) for
// details about the /proc filesystem and its permissions.
Error mapProcUsersGroups(pid_t pid)
{
   char uid_path[PATH_MAX];
   char setgroups_path[PATH_MAX];
   char gid_path[PATH_MAX];

   ::snprintf(uid_path, PATH_MAX, "/proc/%ld/uid_map", (long) pid);
   ::snprintf(setgroups_path, PATH_MAX, "/proc/%ld/setgroups", (long) pid);
   ::snprintf(gid_path, PATH_MAX, "/proc/%ld/gid_map", (long) pid);

   Error error;
   error = mapProcIds(uid_path);
   if (error)
   {
      return Error(permission_denied, error, ERROR_LOCATION);
   }
   error = setProcSetgroupsDeny(setgroups_path);
   if (error)
   {
      return Error(permission_denied, error, ERROR_LOCATION);
   }
   error = mapProcIds(gid_path);
   if (error)
   {
      return Error(permission_denied, error, ERROR_LOCATION);
   }

   return Success();
}


// Create an error associated with a bind mount operation. Annotates the returned error with the
// mount source and target directories.
Error mountError(int err, const rstudio::sandbox::Mount& mount, const ErrorLocation loc)
{
   Error error = systemError(err, "Error in bind mount", loc);
   error.addProperty("source", mount.from);
   error.addProperty("target", mount.to);
   return error;
}


// mount source over target with MS_BIND
Error bindMount(const rstudio::sandbox::Mount& mount)
{
   if (!mount.from.exists())
   {
      return systemError(boost::system::errc::no_such_file_or_directory,
                         "Directory " + mount.from.getAbsolutePath() + " doesn't exist",
                         ERROR_LOCATION);
   }

   if (!mount.to.exists())
   {
      return systemError(boost::system::errc::no_such_file_or_directory,
                         "Directory " + mount.to.getAbsolutePath() + " doesn't exist",
                         ERROR_LOCATION);
   }

   // App-specific dirs shouldn't need devices or setuid binaries
   unsigned long flags = MS_BIND | MS_REC | MS_NODEV | MS_NOSUID;
   if (!mount.writeable)
   {
      flags |= MS_RDONLY;
   }

   int res = ::mount(mount.from.getAbsolutePath().c_str(),
                     mount.to.getAbsolutePath().c_str(),
                     NULL,
                     flags,
                     NULL);
   if (res == -1)
   {
      return mountError(errno, mount, ERROR_LOCATION);
   }

   // re-mount for readonly
   if (!mount.writeable)
   {
      int res = ::mount(NULL,
                        mount.to.getAbsolutePath().c_str(),
                        NULL,
                        MS_REMOUNT | MS_BIND | MS_RDONLY,
                        NULL);
      if (res == -1)
      {
         return mountError(errno, mount, ERROR_LOCATION);
      }
   }

   return Success();
}
