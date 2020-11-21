/*
* SlurmResourceUtilizationStream.cpp
*
* Copyright (C) 2020 by RStudio, PBC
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

#include "SlurmResourceUtilizationStream.hpp"

#include <boost/algorithm/string.hpp>
#include <boost/regex.hpp>

#include <shared_core/SafeConvert.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace slurm {

namespace {

static std::map<std::string, double> kMemoryUnitConversion =
   {
      {"", std::pow(1024, -2)}, {"K", std::pow(1024, -1)}, {"M", 1.0}, {"G", 1024},
      {"T", std::pow(1024, 2)}, {"P", std::pow(1024, 3)}, {"E", std::pow(1024, 4)}
   };
} // anonymous namespace

SlurmResourceUtilizationStream::SlurmResourceUtilizationStream(
   std::string jobId,
   uint64_t requestId,
   std::string username,
   rstudio::job_launcher::impls::slurm::SlurmApiPtr& api,
   rstudio::job_launcher::impls::OnResourceStreamDataFunc onData) :
      ResourceUtilizationStream(requestId, api->ioService(), onData),
      jobId_(std::move(jobId)),
      api_(api),
      timer_(api->ioService()),
      user_(std::move(username))
{
}

Error SlurmResourceUtilizationStream::init()
{
   getMetrics();
   startTimer(boost::posix_time::seconds(1));
   return Success();
}

void SlurmResourceUtilizationStream::cleanup()
{
   timer_.cancel();
}

void SlurmResourceUtilizationStream::startTimer(const boost::posix_time::seconds& seconds)
{
   timer_.expires_from_now(seconds);
   timer_.async_wait(boost::bind(&SlurmResourceUtilizationStream::onTimerCallback,
                                 boost::weak_ptr<SlurmResourceUtilizationStream>(shared_from_this()),
                                 boost::asio::placeholders::error));
}

void SlurmResourceUtilizationStream::onTimerCallback(
   const boost::weak_ptr<SlurmResourceUtilizationStream>& instance,
   const boost::system::error_code& ec)
{
   if (ec == boost::asio::error::operation_aborted)
      return;
      

   if (SharedThis lockedInstance = instance.lock())
   {
      lockedInstance->getMetrics();
      lockedInstance->startTimer(boost::posix_time::seconds(1));
   }
}

void SlurmResourceUtilizationStream::onError(const Error& error)
{
   LOG_ERROR(error);

   // end the stream.
   reportMetrics(json::Object(), true);
}

void SlurmResourceUtilizationStream::getMetrics()
{
   SharedThis instance = shared_from_this();
   Error error = api_->getMetrics(jobId_, user_,
      [instance](const SlurmMetric& metrics, Error error)
      {
         if (error)
            instance->onError(error);
         else
            instance->emitResourceUtilization(metrics.cpuTime,
                                              metrics.virtualMemory,
                                              metrics.residentMemory);
      });

   if (error)
      onError(error);
}

void SlurmResourceUtilizationStream::emitResourceUtilization(
   const std::string& cpuTime,
   const std::string& virtualMemory,
   const std::string& residentMemory)
{
   json::Object resourceUtil;

   // TODO: it may be possible to calculate CPU Utilization by getting job run time and evaluating
   // cpuTime/(numCpus * jobRunTime) - this should give a % <= 100, as seen on windows. For a linux
   // style CPU utilization (where the max % = 100 * numCpus), just omit the numCpus.

   if (!cpuTime.empty())
   {
      double cpuSeconds = 0.0;
      std::vector<std::string> timeSplit;
      boost::split(timeSplit, cpuTime, boost::is_any_of(":."));
      if (timeSplit.size() >= 3)
      {
         // Add hours, minutes, etc.
         size_t lastEle = timeSplit.size();
         if (cpuTime.find('.') != std::string::npos)
            --lastEle;
         const size_t highestPow = lastEle - 1;
         for (size_t i = 0; i < lastEle; ++i)
         {
            cpuSeconds += safe_convert::stringTo(timeSplit[i], 0.0) * std::pow(60, highestPow - i);
         }

         if (lastEle < timeSplit.size())
            cpuSeconds += safe_convert::stringTo(timeSplit[lastEle], 0.0) / 1000.0;
      }

      resourceUtil[ResourceUtilizationStream::Type::CpuTime] = cpuSeconds;
   }

   static const boost::regex memUnitRe("^([\\d]+)([EPGTMK]?)\n?$");
   boost::smatch virtMatches;
   if (boost::regex_match(virtualMemory, virtMatches, memUnitRe) && (virtMatches.size() == 3))
   {
      resourceUtil[ResourceUtilizationStream::Type::VirtualMemory] =
         safe_convert::stringTo(virtMatches[1], 0.0) * kMemoryUnitConversion[virtMatches[2]];
   }

   boost::smatch resMatches;
   if (boost::regex_match(residentMemory, resMatches, memUnitRe) && (resMatches.size() == 3))
   {
      resourceUtil[ResourceUtilizationStream::Type::ResidentMemory] =
         safe_convert::stringTo(resMatches[1], 0.0) * kMemoryUnitConversion[resMatches[2]];
   }

   reportMetrics(resourceUtil, false);
}

} // namespace slurm
} // namespace impls
} // namespace job_launcher
} // namespace rstudio
