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

#include <sched.h>
#include <signal.h>
#include <sys/mount.h>
#include <sys/prctl.h>
#include <linux/fs.h>

#include <iostream>
#include <stdio.h>

#include <boost/bind/bind.hpp>
#include <boost/foreach.hpp>

#include <core/Log.hpp>
#include <shared_core/Error.hpp>
#include <shared_core/FilePath.hpp>
#include <core/ProgramStatus.hpp>

#include <core/system/ProcessArgs.hpp>
#include <core/system/PosixSystem.hpp>
#include <core/system/Process.hpp>
#include <server_core/system/PAMSession.hpp>
#include <core/system/System.hpp>
#include <core/StringUtils.hpp>

#include <core/r_util/RSessionLaunchProfile.hpp>

// imports
using namespace rstudio::core;
using namespace boost::system::errc;

using rstudio::core::system::PAMSession;

// forward declarations
Error bindMount(const rstudio::sandbox::Mount& mount);

namespace { // anonymous namespace

// pipe handle indexes
   const int kPipeRead = 0;
   const int kPipeWrite = 1;

   // Special exit code indicating failure to establish the PAM session.
   const int kAuthFailure = 70;

   // Execute a privileged operation before returning to a specified user.
   void executePrivileged(std::string username, std::string groupname, boost::function<void()> func)
   {
      Error error = rstudio::core::system::restorePriv();
      if (error) {
         LOG_ERROR(error);
      }

      func();

      // The log dir should be owned by the server user, not the sandbox user.
      error = rstudio::core::system::temporarilyDropPriv(username, groupname, false);
      if (error) {
         LOG_ERROR(error);
      }
   }

   // Mark that processes should die when our parent dies.
   void onAfterFork()
   {
      // Set a bit indicating we want to die when our parent dies.
      //
      // SIGTERM is a softer option, but SIGKILL ensures that user code won't
      // trap & prevent death.
      int res = ::prctl(PR_SET_PDEATHSIG, SIGKILL);
      if (res == -1) {
         LOG_ERROR(systemError(errno, ERROR_LOCATION));
      }
   }
} // anonymous name space

int main(int argc, char * const argv[])
{
   try
   {
      // initialize log
      rstudio::core::log::setProgramId("rsandbox");
      rstudio::core::system::initializeStderrLog("rsandbox", rstudio::core::log::LogLevel::WARN);

      // read options
      rstudio::sandbox::Options& options = rstudio::sandbox::options();
      ProgramStatus status = options.read(argc, argv);
      if (status.exit())
         return status.exitCode();

      bool privilegedUser = false;
      if (rstudio::core::system::effectiveUserIsRoot()) {
         privilegedUser = true;
         
      } else if (rstudio::core::system::realUserIsRoot()) {
         privilegedUser = true;
         
         // restore effective root privilege
         Error error = rstudio::core::system::restoreRoot();
         if (error) {
            return rstudio::core::system::exitFailure(error, ERROR_LOCATION);
         }
      }

      if (!rstudio::core::system::effectiveUserIsRoot() && !options.unprivileged()) {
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
         if (mount("none", "/", NULL, MS_SLAVE | MS_REC , NULL) < 0) {
            Error error = systemError(errno, ERROR_LOCATION);
            return rstudio::core::system::exitFailure(error, ERROR_LOCATION);
         }

         // perform the mounts
         BOOST_FOREACH(const rstudio::sandbox::Mount& mount, options.mounts())
         {
            Error error = bindMount(mount);
            if (error)
               return rstudio::core::system::exitFailure(error, ERROR_LOCATION);
         }
      }

      // set USER environment variables
      rstudio::core::system::setenv("USER", options.username());
      rstudio::core::system::setenv("USERNAME", options.username());
      rstudio::core::system::setenv("LOGNAME", options.username());

      // restrict core dumps and ptrace
      Error error = rstudio::core::system::restrictCoreDumps();
      if (error)
         return rstudio::core::system::exitFailure(error, ERROR_LOCATION);

      // NOTE: additional resource related restrictions can be placed
      // on the process by calling:
      //
      //  rstudio::core::system::setProcessLimits
      //

      // drop privilege
      if (rstudio::core::system::effectiveUserIsRoot())
      {
         error = rstudio::core::system::temporarilyDropPriv(options.username(), options.groupname(), false);
         if (error)
            return rstudio::core::system::exitFailure(error, ERROR_LOCATION);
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
            return rstudio::core::system::exitFailure(error, ERROR_LOCATION);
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
      if (!options.pamProfile().empty()) {
         // login (assume priv first)
         executePrivileged(options.username(),
                           options.groupname(),
                           boost::bind(&PAMSession::login, &pamSession,
                                       profile.context.username, profile.password));
         if (pamSession.status() != PAM_SUCCESS) {
            return kAuthFailure;
         }

         // append PAM environment to config
         const rstudio::core::system::Options& pamEnv = pamSession.environment();
         for (rstudio::core::system::Options::const_iterator
                 it = pamEnv.begin();
              it != pamEnv.end();
              ++it) {
            rstudio::core::system::setenv(&profile.config.environment,
                                          it->first,
                                          it->second);
         }
      }

      // append global environment where not overridden
      rstudio::core::system::Options globalEnv;
      rstudio::core::system::environment(&globalEnv);
      for (rstudio::core::system::Options::const_iterator it = globalEnv.begin();
              it != globalEnv.end();
              it++) {
         if(rstudio::core::system::getenv(
                 profile.config.environment,
                 it->first) == std::string()) {
             rstudio::core::system::setenv(&profile.config.environment,
             it->first,
             it->second);
         }
      }

      // permanently switch to our target user as we prepare to run the target command and pipe its
      // STDIN via a child process.
      if (privilegedUser) {
         error = rstudio::core::system::restorePriv();
         if (error) {
            return rstudio::core::system::exitFailure(error, ERROR_LOCATION);
         }

         error = rstudio::core::system::permanentlyDropPriv(options.username(), options.groupname());
         if (error) {
            return rstudio::core::system::exitFailure(error, ERROR_LOCATION);
         }
      }

      // Never run another program / sub-process with a root real or effective uid.
      if (rstudio::core::system::realUserIsRoot() || rstudio::core::system::effectiveUserIsRoot()) {
         Error error = systemError(permission_denied, ERROR_LOCATION);
         return rstudio::core::system::exitFailure(error, ERROR_LOCATION);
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
      if (error) {
         return rstudio::core::system::exitFailure(error, ERROR_LOCATION);
      }

      error = rstudio::core::system::posix::posixCall<pid_t>(::fork, ERROR_LOCATION, &pid);
      if (error) {
         return rstudio::core::system::exitFailure(error, ERROR_LOCATION);
      }

      // After forking, configure process death.
      onAfterFork();

      if (pid==0) {
         // Child. Write STDIN for our parent to STDOUT.

         rstudio::core::system::safePosixCall<int>(boost::bind(::close, fdInput[kPipeRead]), ERROR_LOCATION);
         rstudio::core::system::safePosixCall<int>(boost::bind(::dup2, fdInput[kPipeWrite], STDOUT_FILENO),
                            ERROR_LOCATION);
         std::cout << profile.config.stdInput;
         std::cout.flush();

      } else {
         // Parent.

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

         // NOTE: additional resource related restrictions can be placed
         // on the process by calling:
         //
         //  rstudio::core::system::setProcessLimits
         //

         // Unroll environment config
         rstudio::core::system::ProcessArgs *environment;
         std::vector<std::string> env;
         for(rstudio::core::system::Options::const_iterator it = profile.config.environment.begin();
                 it != profile.config.environment.end();
                 it++) {
             env.push_back(it->first + "=" + it->second);
         }
         environment = new rstudio::core::system::ProcessArgs(env);

         rstudio::core::system::ProcessArgs processArgs(options.commandArgs());
         int res = ::execvpe(options.command().c_str(), processArgs.args(), environment->args());
         if (res == -1) {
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


// form a mount error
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
      flags |= MS_RDONLY;

   int res = ::mount(mount.from.getAbsolutePath().c_str(),
                     mount.to.getAbsolutePath().c_str(),
                     NULL,
                     flags,
                     NULL);
   if (res == -1)
      return mountError(errno, mount, ERROR_LOCATION);

   // re-mount for readonly
   if (!mount.writeable)
   {
      int res = ::mount(NULL,
                        mount.to.getAbsolutePath().c_str(),
                        NULL,
                        MS_REMOUNT | MS_BIND | MS_RDONLY,
                        NULL);
      if (res == -1)
         return mountError(errno, mount, ERROR_LOCATION);
   }

   return Success();
}
