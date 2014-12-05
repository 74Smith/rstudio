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
 * (2) The /home and /tmp directories are then mounted over with the
 * MS_BIND option with existing user directories that are specified on
 * the command line to the sandbox program. As a result of the unmount
 * with CLONE_NEWNS, these mount operations are private to this process.
 * Note that these directories should already exist and be within the
 * /home and /tmp directories (respectively). This mounting is what
 * ensures that programs run with this wrapper can never see the files
 * of other programs run with this wrapper. Note that programs run under
 * the specified user account without the sandbox wrapper can still see
 * these files (this is assumed to be okay precisely because the sandbox
 * wrapper was not used).
 *
 * The net of this is a process that has full access to the system but
 * a private /home and /tmp directory.
 *
 * Note that this is in rough terms a subset of what Docker does: Linux
 * namespaces are used to give processes their own view of the filesystem
 * and then mounts are used to create the correct mappings. In the case
 * of Docker namespaces are also used to provide a private view of
 * PID tables and networking, and the mounts are typically unionfs, aufs,
 * or device mapper based (the mount --bind done here accompishes something
 * very similar without the bonus factor of unioning/layering that
 * Docker has).
 */

#include "SandboxOptions.hpp"

#include <sched.h>
#include <sys/mount.h>

#include <iostream>

#include <core/Log.hpp>
#include <core/Error.hpp>
#include <core/FilePath.hpp>
#include <core/ProgramStatus.hpp>

#include <core/system/ProcessArgs.hpp>
#include <core/system/PosixSystem.hpp>
#include <core/system/Environment.hpp>

// imports
using namespace core;
using namespace boost::system::errc;

// forward declarations
Error bindMount(const FilePath& sourceDir, const FilePath& targetDir);

int main(int argc, char * const argv[]) 
{
   try
   { 
      // initialize log
      initializeStderrLog("rsandbox", core::system::kLogLevelWarning);

      // read options
      sandbox::Options& options = sandbox::options();
      ProgramStatus status = options.read(argc, argv);
      if (status.exit() )
         return status.exitCode();

      // must have priv to run
      if (!core::system::effectiveUserIsRoot())
      {
         Error error = systemError(permission_denied, ERROR_LOCATION);
         return core::system::exitFailure(error, ERROR_LOCATION);
      }

      // unshare filesystem namespace (makes subsequent mounts process private)
      int res = ::unshare(CLONE_NEWNS);
      if (res == -1)
      {
         Error error = systemError(errno, ERROR_LOCATION);
         return core::system::exitFailure(error, ERROR_LOCATION);
      }

      // mount the sandboxed home directory over /home
      FilePath homeDir("/home");
      Error error = bindMount(options.sandboxHome(), homeDir);
      if (error)
         return core::system::exitFailure(error, ERROR_LOCATION);

      // mount the sandboxed temp dirctory over /tmp
      FilePath tmpDir("/tmp");
      error = bindMount(options.sandboxTemp(), tmpDir);
      if (error)
         return core::system::exitFailure(error, ERROR_LOCATION);

      // set HOME and TMP environment variables and cwd to HOME
      core::system::setenv("HOME", homeDir.absolutePath());
      core::system::setenv("TMPDIR", tmpDir.absolutePath());
      error = homeDir.makeCurrentPath();
      if (error)
         return core::system::exitFailure(error, ERROR_LOCATION);

      // restrict core dumps and ptrace
      error = core::system::restrictCoreDumps();
      if (error)
         return core::system::exitFailure(error, ERROR_LOCATION);

      // NOTE: additional resource related restrictions can be placed
      // on the process by calling:
      //
      //  core::system::setProcessLimits
      //

      // drop privillege
      error = core::system::permanentlyDropPriv(options.username());
      if (error)
         return core::system::exitFailure(error, ERROR_LOCATION);

      // execue the command with it's arguments
      core::system::ProcessArgs processArgs(options.commandArgs());
      res = ::execv(options.command().c_str(), processArgs.args());
      if (res == -1)
      {
         Error error = systemError(errno, ERROR_LOCATION);
         return core::system::exitFailure(error, ERROR_LOCATION);
      }

      return EXIT_SUCCESS;

   }
   CATCH_UNEXPECTED_EXCEPTION
   
   // if we got this far we had an unexpected exception
   return EXIT_FAILURE ;
}


// mount source over target with MS_BIND
Error bindMount(const FilePath& sourceDir, const FilePath& targetDir)
{
   int res = ::mount(sourceDir.absolutePath().c_str(),
                     targetDir.absolutePath().c_str(),
                     NULL,
                     MS_BIND,
                     NULL);
   if (res == -1)
   {
      Error error = systemError(errno, "Error in bind mount", ERROR_LOCATION);
      error.addProperty("source", sourceDir);
      error.addProperty("target", targetDir);
      return error;
   }
   else
   {
      return Success();
   }
}


