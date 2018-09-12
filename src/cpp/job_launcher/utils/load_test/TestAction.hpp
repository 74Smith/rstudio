/*
 * TestAction.hpp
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

#ifndef LAUNCHER_UTILS_LOAD_TEST_TEST_ACTION_HPP
#define LAUNCHER_UTILS_LOAD_TEST_TEST_ACTION_HPP

#include <boost/function.hpp>

#include <client/LauncherClient.hpp>

namespace rstudio {
namespace job_launcher {
namespace utils {
namespace load_test {

class TestAction
{
public:
   TestAction(const std::string& name, uint32_t maxOccurrences, const std::string& username) :
      name_(name), maxOccurrences_(maxOccurrences), username_(username) {}

   std::string name() const { return name_; }

   virtual void start(boost::shared_ptr<client::LauncherClient>,
                      const boost::function<void(boost::shared_ptr<TestAction>)>&,
                      const boost::function<void(boost::shared_ptr<TestAction>, const core::Error&)>&) = 0;

   uint32_t maxOccurrences() const { return maxOccurrences_; }

private:
   std::string name_;
   uint32_t maxOccurrences_;

protected:
   std::string username_;
};

typedef boost::shared_ptr<TestAction> TestActionPtr;

#define BASE_THIS()                                              \
(                                                                \
   boost::static_pointer_cast<TestAction>(shared_from_this())    \
)

} // namespace load_test
} // namespace utils
} // namespace job_launcher
} // namespace rstudio

#endif // LAUNCHER_UTILS_LOAD_TEST_TEST_ACTION_HPP
