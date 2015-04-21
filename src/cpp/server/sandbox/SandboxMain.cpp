/*
 * SandboxMain.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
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
 * (3) There are also convenience command line arguments for the /home
 * and /tmp directories (--homedir or -H and --tempdir or -T). These
 * mounts will be executed *after* the explicit --mount commands and
 * will have an additional constraint of requiring the directory mounted
 * from to be within the directory mounted to (to mask the 'private'
 * /home or /tmp from other users). If this validation behavior isn't
 * desired for /home or /tmp then explicit --mount arguments can be used.
 *
 * (4) In all cases if there are mounts for the /home or /tmp directoires
 * then the HOME and TEMPDIR environment variables (respectively)
 * will be set. Further, the process will automatically change it's
 * working directory to /home
 *
 */

#include "SandboxOptions.hpp"

#include <sched.h>
#include <sys/mount.h>
#include <linux/fs.h>

#include <iostream>

#include <boost/foreach.hpp>

#include <core/Log.hpp>
#include <core/Error.hpp>
#include <core/FilePath.hpp>
#include <core/ProgramStatus.hpp>

#include <core/system/ProcessArgs.hpp>
#include <core/system/PosixSystem.hpp>
#include <core/system/Environment.hpp>

// imports
using namespace rstudio::core;
using namespace boost::system::errc;

// forward declarations
Error bindMount(const rstudio::sandbox::Mount& mount);

int main(int argc, char * const argv[]) 
{
   try
   { 
      // initialize log
      initializeStderrLog("rsandbox", rstudio::core::system::kLogLevelWarning);

      // read options
      rstudio::sandbox::Options& options = rstudio::sandbox::options();
      ProgramStatus status = options.read(argc, argv);
      if (status.exit() )
         return status.exitCode();

      // must have priv to run
      if (!rstudio::core::system::effectiveUserIsRoot())
      {
         Error error = systemError(permission_denied, ERROR_LOCATION);
         return rstudio::core::system::exitFailure(error, ERROR_LOCATION);
      }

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

      // set USER environment variables
      rstudio::core::system::setenv("USER", options.username());
      rstudio::core::system::setenv("USERNAME", options.username());
      rstudio::core::system::setenv("LOGNAME", options.username());

      // set HOME if specified
      FilePath homeDir("/home");
      if (options.hasMountTo(homeDir))
      {
         rstudio::core::system::setenv("HOME", homeDir.absolutePath());
      }

      // set TMP if specified
      FilePath tmpDir("/tmp");
      if (options.hasMountTo(tmpDir))
      {
         rstudio::core::system::setenv("TMPDIR", tmpDir.absolutePath());
      }

      // determine if we need to set a working directory (default to
      // /home if the --homedir option was used)
      FilePath workingDir = options.workingDir();
      if (workingDir.empty())
      {
         if (options.hasMountTo(homeDir))
            workingDir = homeDir;
         else
            workingDir = FilePath("/");
      }

      // set working directory if necessary
      if (!workingDir.empty())
      {
         Error error = workingDir.makeCurrentPath();
         if (error)
            return rstudio::core::system::exitFailure(error, ERROR_LOCATION);
      }

      // restrict core dumps and ptrace
      Error error = rstudio::core::system::restrictCoreDumps();
      if (error)
         return rstudio::core::system::exitFailure(error, ERROR_LOCATION);

      // NOTE: additional resource related restrictions can be placed
      // on the process by calling:
      //
      //  rstudio::core::system::setProcessLimits
      //

      // drop privillege
      error = rstudio::core::system::permanentlyDropPriv(options.username());
      if (error)
         return rstudio::core::system::exitFailure(error, ERROR_LOCATION);

      // execue the command with it's arguments
      rstudio::core::system::ProcessArgs processArgs(options.commandArgs());
      res = ::execvp(options.command().c_str(), processArgs.args());
      if (res == -1)
      {
         Error error = systemError(errno, ERROR_LOCATION);
         return rstudio::core::system::exitFailure(error, ERROR_LOCATION);
      }

      return EXIT_SUCCESS;

   }
   CATCH_UNEXPECTED_EXCEPTION
   
   // if we got this far we had an unexpected exception
   return EXIT_FAILURE ;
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
   // App-specific dirs shouldn't need devices or setuid binaries
   unsigned long flags = MS_BIND | MS_REC | MS_NODEV | MS_NOSUID;
   if (!mount.writeable)
      flags |= MS_RDONLY;

   int res = ::mount(mount.from.absolutePath().c_str(),
                     mount.to.absolutePath().c_str(),
                     NULL,
                     flags,
                     NULL);
   if (res == -1)
      return mountError(errno, mount, ERROR_LOCATION);

   // re-mount for readonly
   if (!mount.writeable)
   {
      int res = ::mount(NULL,
                        mount.to.absolutePath().c_str(),
                        NULL,
                        MS_REMOUNT | MS_BIND | MS_RDONLY,
                        NULL);
      if (res == -1)
         return mountError(errno, mount, ERROR_LOCATION);
   }

   return Success();
}


