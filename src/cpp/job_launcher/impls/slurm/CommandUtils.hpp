/*
* CommandUtils.hpp
*
* Copyright (C) 2020 by RStudio, PBC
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

#ifndef LAUNCHER_IMPLS_SLURM_COMMAND_UTILS_HPP
#define LAUNCHER_IMPLS_SLURM_COMMAND_UTILS_HPP

#include <shared_core/Error.hpp>
#include <shared_core/FilePath.hpp>

#include <impls/ProcessSpawning.hpp>

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace slurm {

struct SlurmCommand;

namespace command_utils {

core::Error
getUserHomeDir(const std::string& username, core::FilePath* pHomeDir);

std::string getRealUser(const std::string& username);

core::Error
runCommand(const std::string& command,
           const std::string& username,
           core::system::ProcessResult* pResult);

core::Error
runCommand(const std::string& command,
           const std::string& username,
           const std::vector<std::string>& arguments,
           core::system::ProcessResult* pResult,
           bool logSpawn = true);

core::Error
runCommandAsync(core::system::AsioProcessSupervisor& supervisor,
                const SlurmCommand& slurmCommand,
                const std::string& username,
                const core::system::ProcessCallbacks& callbacks,
                boost::shared_ptr<core::system::AsioAsyncChildProcess>* pChild = nullptr);

core::Error
runCommandAsync(core::system::AsioProcessSupervisor& supervisor,
                const SlurmCommand& slurmCommand,
                const std::string& username,
                const std::vector<std::pair<std::string, std::string> >& environment,
                const core::system::ProcessCallbacks& callbacks,
                boost::shared_ptr<core::system::AsioAsyncChildProcess>* pChild = nullptr,
                bool logSpawn = true);

} // namespace command_utils
} // namespace slurm
} // namespace impls
} // namespace job_launcher
} // namespace rstudio

#endif
