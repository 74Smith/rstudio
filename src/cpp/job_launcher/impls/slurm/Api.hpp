/*
 * Api.hpp
 *
 * Copyright (C) 2018 by RStudio, Inc.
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

#ifndef LAUNCHER_IMPLS_SLURM_API_HPP
#define LAUNCHER_IMPLS_SLURM_API_HPP

#include <core/FilePath.hpp>

#include <impls/ApiBase.hpp>
#include <impls/FrameworkCommunicator.hpp>

namespace rstudio {
namespace core {
namespace system {
class AsioAsyncChildProcess;
class AsioProcessSupervisor;
class ProcessCallbacks;
}
}
}

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace slurm {

using namespace plugins;
namespace json = core::rapid_json;

class Api : public ApiBase
{
public:
   Api(core::system::AsioProcessSupervisor& supervisor,
       boost::shared_ptr<IFrameworkCommunicator> comms);

   virtual ~Api() {}

   core::Error init() override;

protected:
   JobStatusNotifierPtr createJobStatusNotifier() override;
   JobRepositoryPtr createJobRepository() override;

   // Request handler impls
   void getClusterInfo(uint64_t requestId, const std::string& username) override;

private:
   core::system::AsioProcessSupervisor& supervisor_;
   boost::shared_ptr<IFrameworkCommunicator> comms_;

   core::Error bootstrap();

   static std::string buildSshCommand(const std::string& command, const std::string& username);

   core::Error
   runCommand(const std::string& command,
              const std::string& username,
              core::system::ProcessResult* pResult);

   core::Error
   runCommandAsync(const std::string& command,
                   const std::string& username,
                   const core::system::ProcessCallbacks& callbacks,
                   const std::string& stdoutFile = "",
                   const std::string& stderrFile = "",
                   boost::shared_ptr<core::system::AsioAsyncChildProcess>* pChild = nullptr);
};

} // namespace slurm
} // namespace impls
} // namespace job_launcher
} // namespace rstudio

#endif
