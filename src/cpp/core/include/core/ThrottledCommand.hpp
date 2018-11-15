/*
 * ThrottledCommand.hpp
 *
 * Copyright (C) 2009-18 by RStudio, Inc.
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


#ifndef CORE_THROTTLED_COMMAND_HPP
#define CORE_THROTTLED_COMMAND_HPP

#include <boost/utility.hpp>
#include <boost/function.hpp>

#include <boost/date_time/posix_time/posix_time.hpp>

namespace rstudio {
namespace core {

class ThrottledCommand
{
public:
   explicit ThrottledCommand(const boost::posix_time::time_duration& period) {}

   ThrottledCommand(const ThrottledCommand&) = delete;
   ThrottledCommand& operator=(const ThrottledCommand&) = delete;

   // Execute command immediately on the first call; then no more often than every "period"
   // on subsequent calls.
   Error execute(const boost::function<Error()>& command)
   {
      if (lastExecutionTime_ != boost::posix_time::not_a_date_time &&
          now() - lastExecutionTime_ < period_)
      {
         return command();
      }
      return Success();
   }

   // Force next execute to happen immediately
   void reset()
   {
      lastExecutionTime_ = boost::posix_time::not_a_date_time;
   }

private:
   const boost::posix_time::time_duration period_;
   boost::posix_time::ptime lastExecutionTime_ = boost::posix_time::not_a_date_time;

private:
   static boost::posix_time::ptime now()
   {
      return boost::posix_time::microsec_clock::universal_time();
   }
};

} // namespace core
} // namespace rstudio

#endif // CORE_THROTTLED_COMMAND_HPP
