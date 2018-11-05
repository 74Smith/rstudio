/*
 * Api.cpp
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


#include "Api.hpp"

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace slurm {

using namespace core;

Api::Api(const boost::shared_ptr<IFrameworkCommunicator> comms) :
    ApiBase(comms)
{
    ; // Do nothing.
}

Error Api::init() {
    return ApiBase::init();
}

JobStatusNotifierPtr Api::createJobStatusNotifier()
{
    return boost::make_shared<JobStatusNotifier>();
}

JobRepositoryPtr Api::createJobRepository()
{
    return JobRepositoryPtr(new JobRepository());
}

} // namespace slurm
} //namespace impls
} // namespace job_launcher
} // namespace rstudio