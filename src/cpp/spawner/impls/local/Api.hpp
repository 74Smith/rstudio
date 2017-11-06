/*
 * Api.hpp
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

#ifndef SPAWNER_IMPLS_LOCAL_API_HPP
#define SPAWNER_IMPLS_LOCAL_API_HPP

#include <spawner/plugins/PluginRequest.hpp>

namespace rstudio {
namespace spawner {
namespace impls {
namespace local {
namespace api {

static const std::string kSandboxPath("/usr/lib/rstudio-server/bin/rsandbox");

using namespace plugins;

void getClusterInfo(boost::shared_ptr<ClusterInfoRequest> request);
void submitJob(boost::shared_ptr<SubmitJobRequest> request);
void getJobState(boost::shared_ptr<JobStateRequest> request);
void getJobStatus(boost::shared_ptr<JobStatusRequest> request);
void controlJob(boost::shared_ptr<JobControlRequest> request);
void getJobOutput(boost::shared_ptr<JobOutputRequest> request);
void getJobResourceUtilization(boost::shared_ptr<JobResourceUtilizationRequest> request);

} // namespace api
} // namespace local
} // namespace impls
} // namespace spawner
} // namespace rstudio

#endif // SPAWNER_IMPLS_LOCAL_API_HPP
