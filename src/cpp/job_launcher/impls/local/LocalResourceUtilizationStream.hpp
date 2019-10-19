/*
 * LocalResourceUtilizationStream.hpp
 *
 * Copyright (C) 2017-18 by RStudio, Inc.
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

#ifndef LAUNCHER_IMPLS_LOCAL_RESOURCE_UTIL_STREAM_HPP
#define LAUNCHER_IMPLS_LOCAL_RESOURCE_UTIL_STREAM_HPP

#include <map>
#include <vector>

#include <boost/asio/deadline_timer.hpp>
#include <boost/enable_shared_from_this.hpp>

#include <shared_core/Error.hpp>

#include <impls/ResourceUtilizationStream.hpp>

#include "ResourceUtilization.hpp"

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace local {

class LocalResourceUtilizationStream
      : public ResourceUtilizationStream,
        public boost::enable_shared_from_this<LocalResourceUtilizationStream>
{
public:
   LocalResourceUtilizationStream(pid_t pid,
                                  uint64_t requestId,
                                  boost::asio::io_service& ioService,
                                  OnResourceStreamDataFunc onData);

   virtual ~LocalResourceUtilizationStream() {}

   virtual core::Error init();

protected:
   virtual void cleanup();

private:
   ResourceUtilization resourceUtilization_;
   boost::asio::deadline_timer timer_;

   void startTimer();
   static void onTimerCallback(const boost::weak_ptr<LocalResourceUtilizationStream>& instance,
                               const boost::system::error_code& ec);
   void onTimer(const boost::system::error_code& ec);
};

} // namespace local
} // namespace impls
} // namespace job_launcher
} // namespace rstudio

#endif // LAUNCHER_IMPLS_LOCAL_RESOURCE_UTIL_STREAM_HPP
