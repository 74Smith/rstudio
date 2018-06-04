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

#ifndef SPAWNER_UTILS_LOAD_TEST_TEST_ACTION_HPP
#define SPAWNER_UTILS_LOAD_TEST_TEST_ACTION_HPP

#include <boost/function.hpp>

#include <spawner/SpawnerClient.hpp>

namespace rstudio {
namespace spawner {
namespace utils {
namespace load_test {

class TestAction
{
public:
   virtual std::string name() const = 0;

   virtual void start(boost::shared_ptr<SpawnerClient>,
                      const boost::function<void(boost::shared_ptr<TestAction>)>&,
                      const boost::function<void(boost::shared_ptr<TestAction>, const Error&)>&) = 0;


};

typedef boost::shared_ptr<TestAction> TestActionPtr;

} // namespace load_test
} // namespace utils
} // namespace spawner
} // namespace rstudio

#endif // SPAWNER_UTILS_LOAD_TEST_TEST_ACTION_HPP
