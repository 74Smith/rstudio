/*
 * ProcessSpawner.hpp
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

#ifndef SPAWNER_IMPLS_LOCAL_PROCESS_SPAWNER_HPP
#define SPAWNER_IMPLS_LOCAL_PROCESS_SPAWNER_HPP

namespace rstudio {
namespace spawner {
namespace impls {
namespace local {

class ProcessSpawner
{
public:
   static core::Error
   runCommand(const std::string& command, const std::string& username,
              core::system::ProcessResult* pResult);

   static core::Error
   runCommand(const std::string& command, const std::vector<std::string>& args,
              const std::string& user, core::system::ProcessResult* pResult);

   static core::Error
   runCommandAsync(core::system::AsioProcessSupervisor& supervisor,
                   const std::string& command,
                   const std::string& username,
                   const core::system::ProcessCallbacks& callbacks,
                   boost::shared_ptr<core::system::AsioAsyncChildProcess>* pChild);
   static core::Error
   runCommandAsync(core::system::AsioProcessSupervisor& supervisor,
                   const std::string& command, const std::vector<std::string>& args,
                   const std::string& username, const std::string& stdoutFile,
                   const std::string& stderrFile, const std::string& workingDirectory,
                   const std::string& pamProfile, const std::string& password,
                   const std::vector<Mount>& mounts, const core::system::ProcessCallbacks& callbacks,
                   boost::shared_ptr<core::system::AsioAsyncChildProcess>* pChild = nullptr);

   static core::Error
   terminateAsyncChild(const std::string& username,
                       const boost::shared_ptr<core::system::AsioAsyncChildProcess>& child);

private:
   static std::string createSandboxLaunchProfile(const std::string& username, const std::string& password);

   static std::vector<std::string> buildSandboxArgs(const std::string& command,
                                                    const std::vector<std::string>& args,
                                                    const std::string& username);

   static std::vector<std::string> buildSandboxArgs(const std::string& command,
                                                    const std::vector<std::string>& args,
                                                    const std::string& username,
                                                    const std::string& stdoutFile,
                                                    const std::string& stderrFile,
                                                    const std::string& workingDirectory,
                                                    const std::string& pamProfile,
                                                    const std::vector<Mount>& mounts);
};

} // namespace local
} // namespace impls
} // namespace spawner
} // namespace rstudio

#endif // SPAWNER_IMPLS_LOCAL_PROCESS_SPAWNER_HPP
