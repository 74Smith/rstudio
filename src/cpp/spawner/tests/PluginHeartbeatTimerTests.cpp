/*
 * PluginHeartbeatTimerTests.cpp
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

#include <core/json/JsonRpc.hpp>
#include <core/SafeConvert.hpp>
#include <core/Thread.hpp>

#include <spawner/plugins/PluginHeartbeatTimer.hpp>
#include <tests/TestThat.hpp>

#include "IoServiceFixture.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace spawner {
namespace plugins {

context("PluginHeartbeatTimerTests")
{
   test_that("PluginHeartbeatTimer correctly invokes send heartbeat callback")
   {
      IoServiceFixture fixture;

      int invocations = 0;
      boost::mutex mutex;
      boost::condition_variable condition;


      auto onSendHeartbeat = [&]()
      {
         LOCK_MUTEX(mutex)
         {
            ++invocations;
         }
         END_LOCK_MUTEX
      };

      boost::shared_ptr<PluginHeartbeatTimer> timer(
               new PluginHeartbeatTimer(fixture.ioService, 1, onSendHeartbeat));

      timer->start();

      boost::unique_lock<boost::mutex> lock(mutex);
      condition.timed_wait<boost::posix_time::seconds>(lock, boost::posix_time::seconds(5));
      timer->stop();
      lock.unlock();

      CHECK((invocations >= 3 && invocations <= 5));


   }

   test_that("PluginHeartbeatTimer does not invoke send heartbeat callback when heartbeats are sent")
   {
      IoServiceFixture fixture;

      int invocations = 0;
      boost::mutex mutex;
      boost::condition_variable condition;

      auto onSendHeartbeat = [&]()
      {
         LOCK_MUTEX(mutex)
         {
            ++invocations;
         }
         END_LOCK_MUTEX
      };

      boost::shared_ptr<PluginHeartbeatTimer> timer(
               new PluginHeartbeatTimer(fixture.ioService, 3, onSendHeartbeat, 3));

      timer->start();

      for (int i = 0; i < 5; ++i)
      {
         boost::unique_lock<boost::mutex> lock(mutex);
         condition.timed_wait<boost::posix_time::seconds>(lock, boost::posix_time::seconds(1));
         timer->sentHeartbeat();
      }

      timer->stop();

      CHECK(invocations == 0);
   }

   test_that("PluginHeartbeatTimer correctly invokes missed heartbeat callback")
   {
      IoServiceFixture fixture;

      int invocations = 0;
      boost::mutex mutex;
      boost::condition_variable condition;

      auto onMissedHeartbeats = [&]()
      {
         LOCK_MUTEX(mutex)
         {
            ++invocations;
         }
         END_LOCK_MUTEX
      };

      boost::shared_ptr<PluginHeartbeatTimer> timer(
               new PluginHeartbeatTimer(fixture.ioService, 1, boost::function<void()>(),
                                        3, onMissedHeartbeats));

      timer->start();

      boost::unique_lock<boost::mutex> lock(mutex);
      condition.timed_wait<boost::posix_time::seconds>(lock, boost::posix_time::seconds(5));
      timer->stop();
      lock.unlock();

      CHECK(invocations == 1);
   }

   test_that("PluginHeartbeatTimer does not invoke missed heartbeat callback when heartbeats are received")
   {
      IoServiceFixture fixture;

      int invocations = 0;
      boost::mutex mutex;
      boost::condition_variable condition;

      auto onMissedHeartbeats = [&]()
      {
         LOCK_MUTEX(mutex)
         {
            ++invocations;
         }
         END_LOCK_MUTEX
      };

      boost::shared_ptr<PluginHeartbeatTimer> timer(
               new PluginHeartbeatTimer(fixture.ioService, 1, boost::function<void()>(),
                                        3, onMissedHeartbeats));

      timer->start();

      for (int i = 0; i < 5; ++i)
      {
         boost::unique_lock<boost::mutex> lock(mutex);
         condition.timed_wait<boost::posix_time::seconds>(lock, boost::posix_time::seconds(1));
         timer->receivedHeartbeat();
      }

      timer->stop();

      CHECK(invocations == 0);
   }

   test_that("PluginHeartbeatTimer does not invoke missed heartbeat callback when it is set to none")
   {
      IoServiceFixture fixture;

      int invocations = 0;
      boost::mutex mutex;
      boost::condition_variable condition;

      auto onMissedHeartbeats = [&]()
      {
         LOCK_MUTEX(mutex)
         {
            ++invocations;
         }
         END_LOCK_MUTEX
      };

      boost::shared_ptr<PluginHeartbeatTimer> timer(
               new PluginHeartbeatTimer(fixture.ioService, 1, boost::function<void()>(),
                                        boost::none, onMissedHeartbeats));

      timer->start();

      boost::unique_lock<boost::mutex> lock(mutex);
      condition.timed_wait<boost::posix_time::seconds>(lock, boost::posix_time::seconds(5));

      timer->stop();

      CHECK(invocations == 0);
   }
}

} // namespace plugins
} // namespace spawner
} // namespace rstudio
