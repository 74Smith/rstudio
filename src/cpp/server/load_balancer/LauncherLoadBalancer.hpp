/*
 * LauncherLoadBalancer.hpp
 *
 * Copyright (C) 2022 by RStudio, PBC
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

#ifndef SERVER_LAUNCHER_LOAD_BALANCER_HPP
#define SERVER_LAUNCHER_LOAD_BALANCER_HPP

#include <boost/function.hpp>
#include <core/http/AsyncClient.hpp>
#include <core/Result.hpp>
#include <server_core/FileReader.hpp>

namespace rstudio {
namespace core {
   class Error;
}
}

namespace rstudio {
namespace server {
namespace load_balancer {

struct IAuditedJobsConfig
{
   virtual ~IAuditedJobsConfig() = default;
   virtual bool isEnabled() const = 0;
   virtual std::string getPrivateKeyPath() const = 0;
};

core::Result<std::string> initAuditedJobsKeyImpl(
   const IAuditedJobsConfig& config,
   const server_core::IFileReader& fileReader);

void monitorLauncher();
void syncLauncherLoadBalancerNodeState(const boost::function<void()>& onSuccess = boost::function<void()>(),
                                       const core::http::ErrorHandler& onError = core::http::ErrorHandler());

// this function is exposed for testing
std::string truncateJobOutput(const std::string& output, 
                              int maxLogCount, 
                              int logCount);

} // namespace load_balancer
} // namespace server
} // namespace rstudio

#endif // SERVER_LAUNCHER_LOAD_BALANCER_HPP
