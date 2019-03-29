/*
 * PluginHeartbeatTimer.hpp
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

#ifndef LAUNCHER_PLUGINS_PLUGIN_HEARTBEAT_TIMER_HPP
#define LAUNCHER_PLUGINS_PLUGIN_HEARTBEAT_TIMER_HPP

#include <boost/asio/io_service.hpp>
#include <boost/asio/deadline_timer.hpp>
#include <boost/date_time.hpp>
#include <boost/function.hpp>
#include <boost/optional.hpp>
#include <boost/thread/mutex.hpp>
#include <boost/enable_shared_from_this.hpp>

namespace rstudio {
namespace job_launcher {
namespace plugins {

// constants
#define DEFAULT_HEARTBEAT_INTERVAL_SECONDS 5
#define DEFAULT_MAX_MISSED_HEARTBEATS 3

class PluginHeartbeatTimer : public boost::enable_shared_from_this<PluginHeartbeatTimer>
{
public:
   PluginHeartbeatTimer(boost::asio::io_service& ioService,
                        unsigned int heartbeatIntervalSeconds,
                        boost::function<void(void)> onSendHeartbeatTimerElapsed,
                        boost::optional<unsigned int> maxMissedHeartbeats = DEFAULT_MAX_MISSED_HEARTBEATS,
                        boost::function<void(void)> onMissedHeartbeats = boost::function<void(void)>());

   void start();
   void stop();

   // used to notify the timer that we've received a heartbeat
   // and restart the incoming heartbeat timer
   void receivedHeartbeat();

   // used to notify the timer that we've sent a heartbeat
   // and restart the outgoing heartbeat timer
   void sentHeartbeat();

private:
   boost::asio::io_service& ioService_;
   unsigned int heartbeatIntervalSeconds_;
   boost::function<void(void)> onSendHeartbeatTimerElapsed_;
   boost::optional<unsigned int> maxMissedHeartbeats_;
   boost::function<void(void)> onMissedHeartbeats_;
   unsigned int missedHeartbeats_;
   boost::shared_ptr<boost::asio::deadline_timer> sendHeartbeatTimer_;
   boost::shared_ptr<boost::asio::deadline_timer> receiveHeartbeatTimer_;
   bool stopped_;
   boost::mutex mutex_;

   static void onSendHeartbeatTimeoutCallback(const boost::weak_ptr<PluginHeartbeatTimer>& instance,
                                              const boost::system::error_code& ec);
   void onSendHeartbeatTimeout(const boost::system::error_code& ec);

   static void onReceiveHeartbeatTimeoutCallback(const boost::weak_ptr<PluginHeartbeatTimer>& instance,
                                                 const boost::system::error_code& ec);
   void onReceiveHeartbeatTimeout(const boost::system::error_code& ec);
};

} // namespace plugins
} // namespace job_launcher
} // namespace rstudio

#endif // LAUNCHER_PLUGINS_PLUGIN_HEARTBEAT_TIMER_HPP
