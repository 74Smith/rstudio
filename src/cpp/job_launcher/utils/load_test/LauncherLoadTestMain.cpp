/*
 * LauncherLoadTestMain.cpp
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
#include <boost/range/algorithm_ext/erase.hpp>
#include <boost/thread.hpp>

#include <core/http/AsyncClient.hpp>
#include <shared_core/SafeConvert.hpp>
#include <core/system/PosixSystem.hpp>
#include <core/Thread.hpp>

#include <server_core/http/SecureCookie.hpp>

#include <launcher/LauncherConfig.hpp>
#include <client/LauncherClient.hpp>

#include <impls/JobRepository.hpp>

#include "Random.hpp"
#include "LauncherLoadTestOptions.hpp"
#include "TestActions.hpp"

using namespace rstudio;
using namespace rstudio::core;
using namespace rstudio::job_launcher;
using namespace rstudio::job_launcher::impls;
using namespace rstudio::job_launcher::utils::load_test;

namespace {

boost::mutex s_mutex;
boost::condition_variable s_cond;
std::atomic_bool s_stop(false);
std::atomic_bool s_completed(false);
std::atomic_uint s_numOutstanding(0);

std::map<std::string, uint32_t> s_actionSuccesses;
std::map<std::string, uint32_t> s_actionFailures;

boost::asio::io_service s_ioService;
boost::asio::io_service s_clientIoService;
boost::shared_ptr<client::LauncherClient> s_launcherClient;

void signalShutdown()
{
   LOG_INFO_MESSAGE("Stopping test...");

   // signal test threads to stop
   s_stop = true;
}

void onSignal(int signal)
{
   LOG_INFO_MESSAGE("Received signal " + safe_convert::numberToString(signal));
   signalShutdown();
}

Error initClient()
{
   // initialize secure_cookie module (needed by the launcher client)
   Error error = http::secure_cookie::initialize();
   if (error)
      return error;

   // read launcher options
   job_launcher::Config& config = job_launcher::config();
   error = config.read();
   if (error)
      return error;

   // parse the URI we are supposed to listen on and initialize the launcher client appropriately
   std::string address = config.address();
   if (http::util::isNetworkAddress(address))
   {
      if (address == "0.0.0.0" || address == "127.0.0.1")
         address = "localhost";

      // TCP/IP client
      s_launcherClient.reset(new client::LauncherClient(s_clientIoService, address, config.port(), config.enableSsl()));
   }
   else
   {
      // Unix Domain Socket client
      s_launcherClient.reset(new client::LauncherClient(s_clientIoService, address));
   }

   return Success();
}

void onSuccess(TestActionPtr pAction)
{
   if (s_stop)
      return;

   --s_numOutstanding;

   LOG_INFO_MESSAGE("Completed action " + pAction->name());

   LOCK_MUTEX(s_mutex)
   {
      ++(s_actionSuccesses[pAction->name()]);
      if (s_actionFailures.count(pAction->name()) == 0)
      {
         s_actionFailures[pAction->name()] = 0;
      }
   }
   END_LOCK_MUTEX
}

void onError(TestActionPtr pAction,
             const Error& error)
{
   if (s_stop)
      return;

   --s_numOutstanding;

   LOG_ERROR_MESSAGE("Error performing action " + pAction->name());
   LOG_ERROR(error);

   LOCK_MUTEX(s_mutex)
   {
      ++(s_actionFailures[pAction->name()]);
      if (s_actionSuccesses.count(pAction->name()) == 0)
      {
         s_actionSuccesses[pAction->name()] = 0;
      }
   }
   END_LOCK_MUTEX
}

void printStatistics()
{
   for (const std::pair<std::string, uint>& pair : s_actionSuccesses)
   {
      uint actionSuccesses = pair.second;
      const std::string& testName = pair.first;

      uint actionFailures = 0;
      auto iter = s_actionFailures.find(pair.first);
      if (iter != s_actionFailures.end())
         actionFailures = iter->second;

      double percentageSuccessful = (double)actionSuccesses / (double)(actionSuccesses + actionFailures) * 100.0;
      double percentageFailure = 100.0 - percentageSuccessful;

      std::string percentageSuccessfulStr = safe_convert::numberToString(percentageSuccessful);
      std::string percentageFailureStr = safe_convert::numberToString(percentageFailure);

      LOG_INFO_MESSAGE(testName + " - " + safe_convert::numberToString(actionSuccesses) +
                       " successful (" + percentageSuccessfulStr + "%)");
      LOG_INFO_MESSAGE(testName + " - " +  safe_convert::numberToString(actionFailures) +
                       " failures (" + percentageFailureStr + "%)");
   }
}

std::vector<TestActionPtr> s_testActions;
bool s_requestsPerSecondExceeded = false;
uint32_t s_totalActionsThisPeriod = 0;
std::map<std::string, uint32_t> s_actionOccurrences;
boost::condition_variable s_waitCondition;

void onTimerElapsed(boost::shared_ptr<boost::asio::deadline_timer> pTimer,
                    const boost::system::error_code& ec)
{
   if (ec)
      return;

   // reset requests per second tracking variables
   LOCK_MUTEX(s_mutex)
   {
      s_totalActionsThisPeriod = 0;
      s_requestsPerSecondExceeded = false;

      // signal all waiters that they can wake up and start running tests again
      s_waitCondition.notify_all();
   }
   END_LOCK_MUTEX

   // continuously invoke the same callback every second
   pTimer->expires_from_now(boost::posix_time::seconds(1));
   pTimer->async_wait(boost::bind(onTimerElapsed, pTimer, boost::asio::placeholders::error));
}

void registerTestActions()
{
   std::string user = options().user();
   if (user.empty())
      user = core::system::username();

   JobRepositoryPtr repo = boost::make_shared<JobRepository>();

   s_testActions.push_back(boost::make_shared<GetInfoTestAction>(user));
   s_testActions.push_back(boost::make_shared<GetJobsTestAction>(user));
   s_testActions.push_back(boost::make_shared<GetJobTestAction>(repo, user));
   s_testActions.push_back(boost::make_shared<GetJobStatusStreamTestAction>(repo, user));
   s_testActions.push_back(boost::make_shared<GetJobOutputStreamTestAction>(repo, user));
   s_testActions.push_back(boost::make_shared<SubmitJobTestAction>(repo, options().maxJobs(), user));

   // start requests per second refresh timer
   boost::shared_ptr<boost::asio::deadline_timer> pTimer =
         boost::make_shared<boost::asio::deadline_timer>(s_ioService, boost::posix_time::seconds(1));
   pTimer->async_wait(boost::bind(onTimerElapsed, pTimer, boost::asio::placeholders::error));
}

void registerAction(TestActionPtr pAction)
{
   uint32_t numOccurrences = 1;
   auto iter = s_actionOccurrences.find(pAction->name());

   if (iter == s_actionOccurrences.end())
   {
      s_actionOccurrences[pAction->name()] = numOccurrences;
   }
   else
   {
      uint32_t& occurrences = iter->second;
      numOccurrences = ++occurrences;
   }

   // remove the action if the max occurrences has been reached
   if (numOccurrences == pAction->maxOccurrences())
   {
      // max amount of actions has been reached - remove the action from the list
      boost::remove_erase_if(s_testActions,
       [=](TestActionPtr pAct)
       {
          return pAction->name() == pAct->name();
       });
   }

   // increment the total number of actions that have occurred during this period
   if (++s_totalActionsThisPeriod >= options().requestsPerSecond())
   {
      s_requestsPerSecondExceeded = true;
   }
}

TestActionPtr getRandomTestAction()
{
   boost::unique_lock<boost::mutex> lock(s_mutex);

   // if there are no actions to perform or we're stopping, return an empty action
   if (s_testActions.empty() || s_stop)
      return TestActionPtr();

   // ensure we don't attempt too many actions per second
   if (s_requestsPerSecondExceeded)
      s_waitCondition.wait(lock, [&]{return !s_requestsPerSecondExceeded;});

   TestActionPtr pAction = randomElement(s_testActions);
   registerAction(pAction);
   return pAction;
}

void clientThread()
{
   // ensure that the io_service never stops by keeping a work item around
   boost::asio::io_service::work work(s_clientIoService);

   while (!s_stop)
   {
      size_t numExecuted = s_clientIoService.poll();

      if (numExecuted == 0)
      {
         if (s_completed && s_numOutstanding == 0)
         {
            // tests have finished and all pending handlers have been run
            // exit the thread
            return;
         }

         // yield here so we don't keep polling in a tight loop
         // when there are no ready handlers to reduce CPU usage
         boost::thread::yield();
      }
   }
}

void testThread()
{
   while (!s_stop)
   {
      // get a random test action
      TestActionPtr pAction = getRandomTestAction();

      // an empty action ptr indicates that there are no more actions to perform
      // simply return here to stop the thread
      if (!pAction)
         return;

      // perform the test action
      ++s_numOutstanding;
      pAction->start(s_launcherClient, onSuccess, onError);
   }
}

void runIoService()
{
   boost::asio::io_service::work work(s_ioService);

   s_ioService.run();
}

} // anonymous namespace

int main(int argc, char** argv)
{
   core::log::setLogLevel(core::log::LogLevel::INFO);
   core::log::setProgramId("launcher-load-test");
   core::system::initializeStderrLog("launcher-load-test", core::log::LogLevel::INFO);

   // read program options
   std::ostringstream osWarnings;
   ProgramStatus status = options().read(argc, argv, osWarnings) ;
   std::string optionsWarnings = osWarnings.str();

   if (!optionsWarnings.empty())
      program_options::reportWarnings(optionsWarnings, ERROR_LOCATION);

   if (status.exit())
      return status.exitCode() ;

   if (!core::system::effectiveUserIsRoot())
   {
      LOG_WARNING_MESSAGE("You should likely run this program as root, unless you know what you're doing!");
   }

   // initialize launcher client
   Error error = initClient();
   if (error)
   {
      LOG_ERROR(error);
      return EXIT_FAILURE;
   }

   // start main io service thread
   boost::thread ioServiceThread(runIoService);

   // register signal handlers
   boost::asio::signal_set signalSet(s_ioService);
   signalSet.add(SIGINT);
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

   // wait until test threads exit
   for (boost::thread& thread : testThreads)
   {
      thread.join();
   }
   s_completed = true;

   // stop main io service
   s_ioService.stop();

   // wait for client threads to exit
   for (boost::thread& thread: clientThreads)
   {
      thread.join();
   }

   LOG_INFO_MESSAGE("Load test exiting...");

   printStatistics();

   return EXIT_SUCCESS;
}
