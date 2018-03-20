/*
 * ProcessSpawning.hpp
 *
 * Copyright (C) 2017 by RStudio, Inc.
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

#ifndef SPAWNER_IMPLS_LOCAL_PROCESS_SPAWNING_HPP
#define SPAWNER_IMPLS_LOCAL_PROCESS_SPAWNING_HPP

namespace rstudio {
namespace spawner {
namespace impls {
namespace local {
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
terminateAsyncChild(const std::string& username,
                    const boost::shared_ptr<core::system::AsioAsyncChildProcess>& child);

core::Error
killProcess(pid_t pid, const std::string& username, int signal);

// controls whether or not to launch rsandbox in unprivileged mode
// necessary for running within docker containers
// call this method once to set it before invoking the runCommand methods
void setUnprivilegedMode(bool unprivileged);

// controls the location of rsandbox
// this should be called prior to invocation of the runCommand methods
// to override the default hard-coded path
void setRsandboxPath(const std::string& path);

} // namespace process_spawning
} // namespace local
} // namespace impls
} // namespace spawner
} // namespace rstudio

#endif // SPAWNER_IMPLS_LOCAL_PROCESS_SPAWNING_HPP
