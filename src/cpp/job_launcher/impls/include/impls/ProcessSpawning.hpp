/*
 * ProcessSpawning.hpp
 *
 * Copyright (C) 2017-18 by RStudio, Inc.
 *
 * Unless you have received this program directly from RStudio pursuant
 * to the terms of a commercial license agreement with RStudio, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

#include <boost/shared_ptr.hpp>

#include <core/r_util/RSessionLaunchProfile.hpp>
#include <core/system/PosixChildProcess.hpp>
#include <core/system/PosixProcess.hpp>

#include <impls/Job.hpp>

#ifndef LAUNCHER_IMPLS_PROCESS_SPAWNING_HPP
#define LAUNCHER_IMPLS_PROCESS_SPAWNING_HPP

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace process_spawning {

core::Error
runCommand(const std::string& command, const std::string& username,
           core::system::ProcessResult* pResult);

core::Error
runCommand(const std::string& command, const std::vector<std::string>& args,
           const std::string& user, core::system::ProcessResult* pResult);

core::Error
runCommandAsync(core::system::AsioProcessSupervisor& supervisor,
                const std::string& command,
                const std::string& username,
                const core::system::ProcessCallbacks& callbacks,
                boost::shared_ptr<core::system::AsioAsyncChildProcess>* pChild);
core::Error
runCommandAsync(core::system::AsioProcessSupervisor& supervisor,
                bool isShellCommand, const std::string& command,
                const std::vector<std::string>& args, const std::string& stdin,
                const std::vector<std::pair<std::string, std::string> >& environment,
                const std::string& username, const std::string& stdoutFile,
                const std::string& stderrFile, const std::string& workingDirectory,
                const std::string& pamProfile, const std::string& password,
                const std::vector<Mount>& mounts, const core::system::ProcessCallbacks& callbacks,
                boost::shared_ptr<core::system::AsioAsyncChildProcess>* pChild = nullptr);

core::Error
terminateAsyncChild(const boost::shared_ptr<core::system::AsioAsyncChildProcess>& child);

// kills a process and its children
// if ensureChildrenKilled, instead of relying on the process group
// to kill children, the actual process tree is walked to ensure that children
// that have changed their pgid are killed as well. this is more expensive!
core::Error
killProcess(pid_t pid,
            int signal,
            bool ensureChildrenKilled = false);

// controls whether or not to launch rsandbox in unprivileged mode
// necessary for running within docker containers
// call this method once to set it before invoking the runCommand methods
void setUnprivilegedMode(bool unprivileged);

// controls the location of rsandbox
// this should be called prior to invocation of the runCommand methods
// to override the default hard-coded path
void setRsandboxPath(const std::string& path);


// Builds a command for SSH. To use default values for sshUser, sshKeyFile, and username, pass "".
// To use the default port pass 0. To prevent redirecting stdout or stderr to file, pass "" to their
// respective parameters.
std::string buildSshCommand(const std::string& rawCommand,
                            const std::string& sshHost,
                            const std::string& sshUser = "",
                            const std::string& sshKeyFile = "",
                            unsigned int sshPort = 0,
                            const std::string& username = "",
                            const std::string& stdoutFile = "",
                            const std::string& stderrFile = "");

} // namespace process_spawning
} // namespace impls
} // namespace job_launcher
} // namespace rstudio

#endif // LAUNCHER_IMPLS_LOCAL_PROCESS_SPAWNING_HPP
