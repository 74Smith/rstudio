/*
 * PluginHeartbeatTimer.cpp
 *
 * Copyright (C) 2017 by RStudio, Inc.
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

#include <boost/asio.hpp>

#include <core/Thread.hpp>

#include <spawner/plugins/PluginHeartbeatTimer.hpp>

namespace rstudio {
namespace spawner {
namespace plugins {

using namespace core;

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
   boost::posix_time::ptime now = boost::posix_time::second_clock::universal_time();
   lastSentHeartbeatTime_ = now;
   lastReceivedHeartbeatTime_ = now;

   heartbeatTimer_.reset(
            new boost::asio::deadline_timer(ioService_,
                                            boost::posix_time::seconds(heartbeatIntervalSeconds_)));

   heartbeatTimer_->async_wait(boost::bind(&PluginHeartbeatTimer::onHeartbeatTimer,
                                           shared_from_this(),
                                           boost::asio::placeholders::error));
}

void PluginHeartbeatTimer::stop()
{
   LOCK_MUTEX(mutex_)
   {
      stopped_ = true;
      heartbeatTimer_->cancel();
   }
   END_LOCK_MUTEX
}

void PluginHeartbeatTimer::onHeartbeatTimer(const boost::system::error_code& ec)
{
   using namespace boost::posix_time;

   if (ec == boost::asio::error::operation_aborted)
      return;

   ptime now = second_clock::universal_time();
   bool missedHeartbeats = false;

   LOCK_MUTEX(mutex_)
   {
      if (stopped_) return;

      // check the last received heartbeat time to determine if the remote side is heartbeating
      if (maxMissedHeartbeats_ != boost::none)
      {
         if (now - lastReceivedHeartbeatTime_ > seconds(heartbeatIntervalSeconds_))
         {
            missedHeartbeats_ += 1;
            if (missedHeartbeats_ == maxMissedHeartbeats_)
               missedHeartbeats = true;
         }

         if (missedHeartbeats)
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
      }

      // check to see if it's time to send an outgoing heartbeat
      ptime lastHeartbeatTime = lastSentHeartbeatTime_;
      int nextHeartbeatSec = (seconds(heartbeatIntervalSeconds_) - (now - lastHeartbeatTime)).total_seconds();
      if (nextHeartbeatSec <= 0)
      {
         // outgoing heartbeat timeout expired - notify listener
         if (onSendHeartbeatTimerElapsed_)
         {
            const boost::function<void(void)>& onHeartbeat = onSendHeartbeatTimerElapsed_;
            ioService_.post([onHeartbeat]{onHeartbeat();});
         }

         nextHeartbeatSec = heartbeatIntervalSeconds_;
      }

      // reset timer
      heartbeatTimer_.reset(new boost::asio::deadline_timer(ioService_,
                                                            boost::posix_time::seconds(nextHeartbeatSec)));
      heartbeatTimer_->async_wait(boost::bind(&PluginHeartbeatTimer::onHeartbeatTimer,
                                              shared_from_this(),
                                              boost::asio::placeholders::error));
   }
   END_LOCK_MUTEX
}

void PluginHeartbeatTimer::receivedHeartbeat()
{
   LOCK_MUTEX(mutex_)
   {
      lastReceivedHeartbeatTime_ = boost::posix_time::second_clock::universal_time();
      missedHeartbeats_ = 0;
   }
   END_LOCK_MUTEX
}

void PluginHeartbeatTimer::sentHeartbeat()
{
   LOCK_MUTEX(mutex_)
   {
      lastSentHeartbeatTime_ = boost::posix_time::second_clock::universal_time();
   }
   END_LOCK_MUTEX
}

} // namespace plugins
} // namespace spawner
} // namespace rstudio
