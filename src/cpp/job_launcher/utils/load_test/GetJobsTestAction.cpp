/*
 * GetJobsTestAction.cpp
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

#include <launcher/LauncherConfig.hpp>

#include "Random.hpp"
#include "GetJobsTestAction.hpp"

namespace rstudio {
namespace job_launcher {
namespace utils {
namespace load_test {

GetJobsTestAction::GetJobsTestAction(const std::string& username) :
   TestAction("GetJobsTestAction", 0, username)
{
}

void GetJobsTestAction::start(boost::shared_ptr<client::LauncherClient> pClient,
                                const boost::function<void(TestActionPtr)>& onSuccess,
                                const boost::function<void(TestActionPtr, const core::Error&)>& onFailure)
{
   pClient->getJobs({}, // all fields
                    {}, // all statuses
                    {}, // all tags
                    username_,
                    boost::bind(onSuccess, BASE_THIS()),
                    boost::bind(onFailure, BASE_THIS(), _1));
}

} // namespace load_test
} // namespace utils
} // namespace job_launcher
} // namespace rstudio

