/*
 * GetJobStatusStreamTestAction.hpp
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

#ifndef LAUNCHER_UTILS_LOAD_TEST_GET_JOB_STATUS_STREAM_TEST_ACTION_HPP
#define LAUNCHER_UTILS_LOAD_TEST_GET_JOB_STATUS_STREAM_TEST_ACTION_HPP

#include <boost/enable_shared_from_this.hpp>

#include <impls/JobRepository.hpp>

#include "TestAction.hpp"

namespace rstudio {
namespace job_launcher {
namespace utils {
namespace load_test {

class GetJobStatusStreamTestAction : public TestAction,
                                     public boost::enable_shared_from_this<GetJobStatusStreamTestAction>
{
public:
   GetJobStatusStreamTestAction(const impls::JobRepositoryPtr& jobs,
                                const std::string& username);

   void start(boost::shared_ptr<client::LauncherClient> pClient,
              const boost::function<void(TestActionPtr)>& onSuccess,
              const boost::function<void(TestActionPtr, const core::Error&)>& onFailure);

private:
   impls::JobRepositoryPtr jobs_;
};

} // namespace load_test
} // namespace utils
} // namespace job_launcher
} // namespace rstudio

#endif // LAUNCHER_UTILS_LOAD_TEST_GET_JOB_STATUS_STREAM_TEST_ACTION_HPP
