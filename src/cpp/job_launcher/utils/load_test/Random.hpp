/*
 * Random.hpp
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

#ifndef RSTUDIO_LAUNCHER_UTILS_LOAD_TEST_RANDOM_HPP
#define RSTUDIO_LAUNCHER_UTILS_LOAD_TEST_RANDOM_HPP

#include <boost/random.hpp>

namespace rstudio {
namespace job_launcher {
namespace utils {
namespace load_test {

static boost::random::mt19937 s_random(::time(NULL));

template <typename T>
const T& randomElement(const std::vector<T>& elements)
{
   BOOST_ASSERT(elements.size() != 0);

   boost::random::uniform_int_distribution<> distribution(0, elements.size() - 1);
   int index = distribution(s_random);

   return elements.at(index);
}

} // namespace load_test
} // namespace utils
} // namespace job_launcher
} // namespace rstudio


#endif // RSTUDIO_LAUNCHER_UTILS_LOAD_TEST_RANDOM_HPP
