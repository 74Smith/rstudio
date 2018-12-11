/*
 * GetJobStatusStreamTestAction.cpp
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
#include "GetJobStatusStreamTestAction.hpp"

namespace rstudio {
namespace job_launcher {
namespace utils {
namespace load_test {

GetJobStatusStreamTestAction::GetJobStatusStreamTestAction(const impls::JobRepositoryPtr& jobs,
                                                           const std::string& username) :
   TestAction("GetJobStatusStreamTestAction", 0, username),
   jobs_(jobs)
{
}

void GetJobStatusStreamTestAction::start(boost::shared_ptr<client::LauncherClient> pClient,
                                         const boost::function<void(TestActionPtr)>& onSuccess,
                                         const boost::function<void(TestActionPtr, const core::Error&)>& onFailure)
{
   std::vector<impls::JobPtr> jobs = jobs_->jobs(username_);

   if (jobs.empty())
   {
      onSuccess(BASE_THIS());
      return;
   }

   auto onStatus = [=](const std::string& status)
   {
      if (impls::Job::Status::isTerminal(status))
      {
         onSuccess(BASE_THIS());

         // stop stream
         return false;
      }

      // continue streaming until we get terminal status
      return true;
   };

   impls::JobPtr job = randomElement(jobs_->jobs(username_));
   pClient->getJobStatus(job->id,
                         username_,
                         boost::bind<bool>(onStatus, _1),
                         boost::bind(onFailure, BASE_THIS(), _1));
}

} // namespace load_test
} // namespace utils
} // namespace job_launcher
} // namespace rstudio

