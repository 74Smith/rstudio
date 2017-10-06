/*
 * PluginTests.cpp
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

#include <spawner/plugins/PluginManager.hpp>
#include <tests/TestThat.hpp>

#include "IoServiceFixture.hpp"
#include "MemoryAsioChildProcess.hpp"
#include "PluginFixture.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace spawner {
namespace plugins {

boost::shared_ptr<Plugin> pluginFactory(boost::asio::io_service& ioService,
                                        const boost::shared_ptr<Cluster>& cluster,
                                        PluginCallbacks callbacks,
                                        const PluginFixture& pluginFixture)
{
   return boost::shared_ptr<Plugin>(
            new Plugin(ioService, cluster, callbacks, pluginFixture.factory, 1, 1, 3));
}

context("PluginManagerTests")
{
   test_that("PluginManager fails to start when a plugin fails to start")
   {
      IoServiceFixture ioFixture;
      PluginFixture pluginFixture;
      PluginCallbacks callbacks;

      std::vector<boost::shared_ptr<Cluster> > clusters;
      clusters.push_back(boost::shared_ptr<Cluster>(
                            new Cluster("Non-existent", "Fake Cluster", "/tmp")));
      clusters.push_back(boost::shared_ptr<Cluster>(
                            new Cluster("Non-existent", "Fake Cluster 2", "/tmp/23532afjasf/non-existent")));


      PluginManager manager(ioFixture.ioService, clusters, boost::function<void()>(),
                            boost::bind(&pluginFactory, _1, _2, _3, boost::cref(pluginFixture)));

      Error error = manager.start();
      CHECK(error);

      CHECK(manager.stop());
   }

   test_that("PluginManager starts successfully when all plugins start")
   {
      IoServiceFixture ioFixture;
      PluginFixture pluginFixture;
      PluginCallbacks callbacks;

      std::vector<boost::shared_ptr<Cluster> > clusters;
      clusters.push_back(boost::shared_ptr<Cluster>(
                            new Cluster("Non-existent", "Fake Cluster", "/tmp")));

      PluginManager manager(ioFixture.ioService, clusters, boost::function<void()>(),
                            boost::bind(&pluginFactory, _1, _2, _3, boost::cref(pluginFixture)));

      Error error = manager.start();
      CHECK_FALSE(error);

      CHECK(manager.stop());
   }

   test_that("PluginManager starts successfully when all plugins start")
   {
      IoServiceFixture ioFixture;
      PluginFixture pluginFixture;
      PluginCallbacks callbacks;

      std::vector<boost::shared_ptr<Cluster> > clusters;
      clusters.push_back(boost::shared_ptr<Cluster>(
                            new Cluster("Non-existent", "Fake Cluster", "/tmp")));

      PluginManager manager(ioFixture.ioService, clusters, boost::function<void()>(),
                            boost::bind(&pluginFactory, _1, _2, _3, boost::cref(pluginFixture)));

      Error error = manager.start();
      CHECK_FALSE(error);

      CHECK(manager.stop());
   }
}

} // namespace plugins
} // namespace spawner
} // namespace rstudio
