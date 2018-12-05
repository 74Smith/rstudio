/*
 * PluginHeartbeatTimer.cpp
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

#include <launcher/plugins/PluginHeartbeatTimer.hpp>

#include <boost/asio.hpp>
#include <boost/thread.hpp>

namespace rstudio {
namespace job_launcher {
namespace plugins {

PluginHeartbeatTimer::PluginHeartbeatTimer(rstudio_boost::asio::io_service &ioService,
                                           unsigned int heartbeatIntervalSeconds,
                                           boost::function<void(void)> onSendHeartbeatTimerElapsed,
                                           boost::optional<unsigned int> maxMissedHeartbeats,
                                           boost::function<void ()> onMissedHeartbeats) :
   ioService_(ioService), heartbeatIntervalSeconds_(heartbeatIntervalSeconds),
   onSendHeartbeatTimerElapsed_(onSendHeartbeatTimerElapsed),
   maxMissedHeartbeats_(maxMissedHeartbeats), onMissedHeartbeats_(onMissedHeartbeats), missedHeartbeats_(0),
   stopped_(false)
{
}

void PluginHeartbeatTimer::start()
{
   // do not heartbeat if disabled
   if (heartbeatIntervalSeconds_ == 0)
      return;

   sendHeartbeatTimer_.reset(
            new boost::asio::deadline_timer(ioService_,
                                            boost::posix_time::seconds(heartbeatIntervalSeconds_)));

   sendHeartbeatTimer_->async_wait(boost::bind(&PluginHeartbeatTimer::onSendHeartbeatTimeoutCallback,
                                               boost::weak_ptr<PluginHeartbeatTimer>(shared_from_this()),
                                               boost::asio::placeholders::error));

   if (maxMissedHeartbeats_ != boost::none)
   {
      receiveHeartbeatTimer_.reset(
               new boost::asio::deadline_timer(ioService_,
                                               boost::posix_time::seconds(heartbeatIntervalSeconds_)));

      receiveHeartbeatTimer_->async_wait(boost::bind(&PluginHeartbeatTimer::onReceiveHeartbeatTimeoutCallback,
                                                     boost::weak_ptr<PluginHeartbeatTimer>(shared_from_this()),
                                                     boost::asio::placeholders::error));
   }
}

void PluginHeartbeatTimer::stop()
{
   boost::unique_lock<boost::mutex> lock(mutex_);

   stopped_ = true;

   if (heartbeatIntervalSeconds_ == 0)
      return;

   sendHeartbeatTimer_->cancel();

   if (receiveHeartbeatTimer_)
      receiveHeartbeatTimer_->cancel();

}

void PluginHeartbeatTimer::
onSendHeartbeatTimeoutCallback(const boost::weak_ptr<PluginHeartbeatTimer>& instance,
                               const boost::system::error_code& ec)
{
   if (boost::shared_ptr<PluginHeartbeatTimer> timer = instance.lock())
   {
      timer->onSendHeartbeatTimeout(ec);
   }
}

void PluginHeartbeatTimer::onSendHeartbeatTimeout(const boost::system::error_code& ec)
{
   if (ec == boost::asio::error::operation_aborted)
      return;

   boost::unique_lock<boost::mutex> lock(mutex_);

   if (stopped_) return;

   // outgoing heartbeat timeout expired - notify listener
   if (onSendHeartbeatTimerElapsed_)
   {
      const boost::function<void(void)>& onHeartbeat = onSendHeartbeatTimerElapsed_;
      ioService_.post([onHeartbeat]{onHeartbeat();});
   }

   // reset timer
   sendHeartbeatTimer_->expires_from_now(boost::posix_time::seconds(heartbeatIntervalSeconds_));
   sendHeartbeatTimer_->async_wait(boost::bind(&PluginHeartbeatTimer::onSendHeartbeatTimeoutCallback,
                                               boost::weak_ptr<PluginHeartbeatTimer>(shared_from_this()),
                                               boost::asio::placeholders::error));
}

void PluginHeartbeatTimer::
onReceiveHeartbeatTimeoutCallback(const boost::weak_ptr<PluginHeartbeatTimer>& instance,
                                  const boost::system::error_code& ec)
{
   if (boost::shared_ptr<PluginHeartbeatTimer> timer = instance.lock())
   {
      timer->onReceiveHeartbeatTimeout(ec);
   }
}

void PluginHeartbeatTimer::onReceiveHeartbeatTimeout(const boost::system::error_code& ec)
{
   if (ec == boost::asio::error::operation_aborted)
      return;

   boost::unique_lock<boost::mutex> lock(mutex_);

   if (stopped_) return;

   if (maxMissedHeartbeats_ == boost::none)
      return;

   // check if the remote side has missed the max amount of heartbeats
   if (++missedHeartbeats_ == maxMissedHeartbeats_)
   {
      if (onMissedHeartbeats_)
      {
         // notify listener that we have missed heartbeats
         // we do a function copy here so we do not depend on any member variables
         // as it is possible that while invoking the callback, we are destroyed
         const boost::function<void(void)>& onMissedHeartbeats = onMissedHeartbeats_;
         ioService_.post([onMissedHeartbeats]{onMissedHeartbeats();});
      }
   }

   // reset timer
   receiveHeartbeatTimer_->expires_from_now(boost::posix_time::seconds(heartbeatIntervalSeconds_));
   receiveHeartbeatTimer_->async_wait(boost::bind(&PluginHeartbeatTimer::onReceiveHeartbeatTimeoutCallback,
                                                  boost::weak_ptr<PluginHeartbeatTimer>(shared_from_this()),
                                                  boost::asio::placeholders::error));

}

void PluginHeartbeatTimer::receivedHeartbeat()
{
   boost::unique_lock<boost::mutex> lock(mutex_);

   if (heartbeatIntervalSeconds_ == 0)
      return;

   missedHeartbeats_ = 0;

   // reset timer
   if (receiveHeartbeatTimer_->expires_from_now(boost::posix_time::seconds(heartbeatIntervalSeconds_)) > 0)
   {
      receiveHeartbeatTimer_->async_wait(boost::bind(&PluginHeartbeatTimer::onReceiveHeartbeatTimeout,
                                                     shared_from_this(),
                                                     boost::asio::placeholders::error));
   }
}

void PluginHeartbeatTimer::sentHeartbeat()
{
   boost::unique_lock<boost::mutex> lock(mutex_);

   if (heartbeatIntervalSeconds_ == 0)
      return;

   // reset timer
   if (sendHeartbeatTimer_->expires_from_now(boost::posix_time::seconds(heartbeatIntervalSeconds_)) > 0)
   {
      sendHeartbeatTimer_->async_wait(boost::bind(&PluginHeartbeatTimer::onSendHeartbeatTimeout,
                                                  shared_from_this(),
                                                  boost::asio::placeholders::error));
   }
}

} // namespace plugins
} // namespace job_launcher
} // namespace rstudio
