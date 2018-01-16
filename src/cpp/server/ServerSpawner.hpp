/*
 * ServerSpawner.hpp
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

#ifndef SERVER_SPAWNER_HPP
#define SERVER_SPAWNER_HPP

#include <core/Error.hpp>
#include <core/http/AsyncClient.hpp>
#include <core/r_util/RSessionLaunchProfile.hpp>

#include <impls/Job.hpp>

namespace rstudio {
namespace server {
namespace spawner {

typedef boost::function<void(const std::vector<rstudio::spawner::impls::JobPtr>&)> GetJobsCompletionHandler;
typedef boost::function<void(const std::vector<std::string>&)> GetJobNetworkCompletionHandler;

core::Error launchSession(boost::asio::io_service& ioService,
                          core::r_util::SessionLaunchProfile profile,
                          const std::vector<std::string>& args,
                          const core::http::Request& request,
                          const core::http::ResponseHandler& responseHandler,
                          const core::http::ErrorHandler& errorHandler);

void getSessionIps(boost::asio::io_service& ioService,
                   const std::string& sessionIdentifier,
                   const std::string& username,
                   const GetJobNetworkCompletionHandler& onComplete,
                   const core::http::ErrorHandler& errorHandler);

core::Error initialize();

} // namespace spawner
} // namespace server
} // namespace rstudio

#endif // SERVER_SPAWNER_HPP

