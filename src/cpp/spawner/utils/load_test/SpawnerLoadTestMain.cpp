/*
 * SpawnerLoadTestMain.cpp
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

#include <stdlib.h>

#include <boost/asio.hpp>
#include <boost/thread.hpp>

#include <core/http/AsyncClient.hpp>
#include <core/system/PosixSystem.hpp>
#include <core/Thread.hpp>
#include <server_core/http/SecureCookie.hpp>

#include <spawner/SpawnerConfig.hpp>
#include <spawner/SpawnerClient.hpp>

#include "Random.hpp"
#include "SpawnerLoadTestOptions.hpp"
#include "TestActions.hpp"

using namespace rstudio;
using namespace rstudio::core;
using namespace rstudio::spawner;
using namespace rstudio::spawner::utils::load_test;

namespace {

boost::mutex s_mutex;
boost::condition_variable s_cond;
std::atomic_bool s_stop(false);

std::map<std::string, std::atomic<uint32_t> > s_actionSuccesses;
std::map<std::string, std::atomic<uint32_t> > s_actionFailures;

boost::asio::io_service s_ioService;
boost::shared_ptr<SpawnerClient> s_spawnerClient;

void signalShutdown()
{
   LOG_INFO_MESSAGE("Stopping test...");

   // signal test threads to stop
   s_stop = true;

   // signal client threads to stop
   s_ioService.stop();
}

void onSignal(int signal)
{
   LOG_INFO_MESSAGE("Received signal " + safe_convert::numberToString(signal));
   signalShutdown();
}

Error initClient()
{
   // initialize secure_cookie module (needed by the spawner client)
   Error error = http::secure_cookie::initialize();
   if (error)
      return error;

   // read spawner options
   spawner::Config& config = spawner::config();
   error = config.read();
   if (error)
      return error;

   // parse the URI we are supposed to listen on and initialize the spawner client appropriately
   std::string address = config.address();
   if (http::util::isNetworkAddress(address))
   {
      if (address == "0.0.0.0" || address == "127.0.0.1")
         address = "localhost";

      // TCP/IP client
      s_spawnerClient.reset(new SpawnerClient(s_ioService, address, config.port(), config.enableSsl()));
   }
   else
   {
      // Unix Domain Socket client
      s_spawnerClient.reset(new SpawnerClient(s_ioService, address));
   }

   return Success();
}

void onSuccess(TestActionPtr pAction)
{
   if (s_stop)
      return;

   LOG_INFO_MESSAGE("Completed action " + pAction->name());

   LOCK_MUTEX(s_mutex)
   {
      ++(s_actionSuccesses[pAction->name()]);
   }
   END_LOCK_MUTEX
}

void onError(TestActionPtr pAction,
             const Error& error)
{
   if (s_stop)
      return;

   LOG_ERROR_MESSAGE("Error performing action " + pAction->name());
   LOG_ERROR(error);

   LOCK_MUTEX(s_mutex)
   {
      ++(s_actionFailures[pAction->name()]);
   }
   END_LOCK_MUTEX
}

std::vector<TestActionPtr> s_testActions;

void registerTestActions()
{
   s_testActions.push_back(boost::make_shared<SubmitJobTestAction>());
}

TestActionPtr getRandomTestAction()
{
   return randomElement(s_testActions);
}

void clientThread()
{
   boost::asio::io_service::work work(s_ioService);

   s_ioService.run();
}

void testThread()
{
   while (!s_stop)
   {
      // perform a random test action
      TestActionPtr pAction = getRandomTestAction();
      pAction->start(s_spawnerClient, onSuccess, onError);
   }
}

} // anonymous namespace

int main(int argc, char** argv)
{
   core::system::initializeStderrLog("spawner-load-test", core::system::kLogLevelInfo);

   // read program options
   std::ostringstream osWarnings;
   ProgramStatus status = options().read(argc, argv, osWarnings) ;
   std::string optionsWarnings = osWarnings.str();

   if (!optionsWarnings.empty())
      program_options::reportWarnings(optionsWarnings, ERROR_LOCATION);

   if (status.exit())
      return status.exitCode() ;

   // initialize spawner client
   Error error = initClient();
   if (error)
   {
      LOG_ERROR(error);
      return EXIT_FAILURE;
   }

   // register signal handlers
   boost::asio::signal_set signalSet(s_ioService);
   signalSet.add(SIGINT);
   signalSet.add(SIGHUP);
   signalSet.add(SIGTERM);
   signalSet.async_wait(boost::bind(&onSignal, _2));

   // set up test actions that can be performed
   registerTestActions();

   // start client thread pool
   std::vector<boost::thread> clientThreads;
   for (size_t i = 0; i < options().numThreads(); ++i)
   {
      clientThreads.emplace_back(clientThread);
   }

   // start test thread pool
   std::vector<boost::thread> testThreads;
   for (size_t i = 0; i < options().numThreads(); ++i)
   {
      testThreads.emplace_back(testThread);
   }

   // wait until client threads exit
   for (boost::thread& thread: clientThreads)
   {
      thread.join();
   }

   // wait until test threads exit
   for (boost::thread& thread : testThreads)
   {
      thread.join();
   }

   LOG_INFO_MESSAGE("Load test exiting...");
   return EXIT_SUCCESS;
}
