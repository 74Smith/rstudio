/*
 * GetJobOutputStreamTestAction.cpp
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

#include <core/SafeConvert.hpp>

#include <launcher/LauncherConfig.hpp>

#include "Random.hpp"
#include "GetJobOutputStreamTestAction.hpp"

namespace rstudio {
namespace job_launcher {
namespace utils {
namespace load_test {

GetJobOutputStreamTestAction::GetJobOutputStreamTestAction(const impls::JobRepositoryPtr& jobs,
                                                           const std::string& username) :
   TestAction("GetJobOutputStreamTestAction", 0, username),
   jobs_(jobs)
{
}

void GetJobOutputStreamTestAction::start(boost::shared_ptr<client::LauncherClient> pClient,
                                         const boost::function<void(TestActionPtr)>& onSuccess,
                                         const boost::function<void(TestActionPtr, const core::Error&)>& onFailure)
{
   std::vector<impls::JobPtr> jobs = jobs_->jobs(username_);

   if (jobs.empty())
   {
      onSuccess(BASE_THIS());
      return;
   }

   boost::shared_ptr<std::string> output = boost::make_shared<std::string>();

   std::string expectedOutput;
   for (int i = 1; i <= 30; ++i)
   {
      expectedOutput += core::safe_convert::numberToString(i) + "\n";
   }

   auto onOutput = [=](const core::rapid_json::Object& json) mutable
   {
      if (json.empty())
      {
         if (*output == expectedOutput)
         {
            onSuccess(BASE_THIS());
            return false;
         }

         onFailure(BASE_THIS(),
                   core::systemError(boost::system::errc::protocol_error,
                                     "Stream ended but output was incomplete",
                                     ERROR_LOCATION));
         return false;
      }

      std::string outputType, outputStr;
      core::Error error = core::rapid_json::readObject(json,
                                                       "outputType", &outputType,
                                                       "output", &outputStr);
      if (error)
      {
         onFailure(BASE_THIS(), error);
         return false;
      }

      if (outputType == "stderr")
      {
         // we do not care about any stderr
         // keep streaming
         return true;
      }

      *output += outputStr;

      // keep streaming
      return true;
   };

   impls::JobPtr job = randomElement(jobs_->jobs(username_));
   pClient->getJobOutput(job->id,
                         username_,
                         onOutput,
                         boost::bind(onFailure, BASE_THIS(), _1));
}

} // namespace load_test
} // namespace utils
} // namespace job_launcher
} // namespace rstudio

