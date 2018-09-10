/*
 * SubmitJobTestAction.cpp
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
#include "SubmitJobTestAction.hpp"

namespace rstudio {
namespace job_launcher {
namespace utils {
namespace load_test {

SubmitJobTestAction::SubmitJobTestAction(const impls::JobRepositoryPtr& jobs,
                                         uint32_t maxOccurrences,
                                         const std::string& username) :
   TestAction("SubmitJob", maxOccurrences, username),
   jobs_(jobs)
{
}

void SubmitJobTestAction::start(boost::shared_ptr<client::LauncherClient> pClient,
                                const boost::function<void(TestActionPtr)>& onSuccess,
                                const boost::function<void(TestActionPtr, const core::Error&)>& onFailure)
{
   impls::Job job;
   job.name = "Load Test Job";
   job.cluster = randomElement(job_launcher::config().clusters())->name();
   job.user = username_;
   job.command = "for i in `seq 1 30`; do echo \"$i\" && sleep 1; done";

   client::GetJobCompletionHandler onComplete = [=](const job_launcher::impls::JobPtr& pJob)
   {
      jobs_->insertJob(pJob);
      onSuccess(BASE_THIS());
   };

   pClient->submitJob(username_,
                      job,
                      onComplete,
                      boost::bind(onFailure, BASE_THIS(), _1));
}

} // namespace load_test
} // namespace utils
} // namespace job_launcher
} // namespace rstudio

