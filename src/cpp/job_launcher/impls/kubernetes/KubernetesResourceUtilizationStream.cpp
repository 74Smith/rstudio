/*
 * KubernetesResourceUtilizationStream.cpp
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

#include "KubernetesResourceUtilizationStream.hpp"

#include <boost/asio.hpp>
#include <boost/bind.hpp>

#include <core/json/RapidJsonRpc.hpp>
#include <core/SafeConvert.hpp>

#include "KubernetesObjectHelpers.hpp"

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace kubernetes {

using namespace core;
namespace json = rapid_json;

KubernetesResourceUtilizationStream::KubernetesResourceUtilizationStream(const std::string& jobId,
                                                                         uint64_t requestId,
                                                                         KubernetesApiPtr& api,
                                                                         OnResourceStreamDataFunc onData) :
   ResourceUtilizationStream(requestId, api->ioService(), onData),
   jobId_(jobId), api_(api), timer_(api->ioService())
{
}

Error KubernetesResourceUtilizationStream::init()
{
   getMetrics();
   return Success();
}

void KubernetesResourceUtilizationStream::getMetrics()
{
   SharedThis instance = shared_from_this();

   api_->getJobPods(jobId_,
    [=](const json::Array& pods)
    {
       // jobs should only have one pod
       // simply read the first pod in the list
       if (pods.size() == 0)
       {
          // no pods for the job, try again later
          instance->startTimer(boost::posix_time::seconds(10));
          return;
       }

       // getJobPods ensures that the returned array values are objects
       const json::Value& val = pods.front();
       const json::Object& pod = val.get_obj();

       std::string podName;
       Error error = getPodNameFromPodObject(pod, &podName);
       if (error)
       {
          instance->onError(error);
          return;
       }

       // get the latest snapshot of resource utilization data from kubernetes
       api_->getPodMetrics(podName,
        [=](const json::Object& metrics)
        {
           // get the metrics window, which indicate how often metrics are updated
           std::string window;
           Error error = json::readObject(metrics, "window", &window);
           if (error)
           {
              instance->onError(error);
              return;
           }

           // get the cpu and memory usage
           json::Array containers;
           error = json::readObject(metrics, "containers", &containers);
           if (error)
           {
              instance->onError(error);
              return;
           }

           // should only have one container
           // simply read the first container (like we did with pods)
           if (containers.size() == 0)
           {
              // no containers for the job, so try again later
              instance->startTimer(boost::posix_time::seconds(10));
              return;
           }

           const json::Value& val = containers.front();
           if (val.type() != json::ObjectType)
           {
              instance->onError(Error(core::json::errc::ParamTypeMismatch, ERROR_LOCATION));
              return;
           }

           const json::Object& container = val.get_obj();

           json::Object usage;
           error = json::readObject(container, "usage", &usage);
           if (error)
           {
              instance->onError(error);
              return;
           }

           std::string cpu, memory;
           error = json::readObject(usage,
                                    "cpu", &cpu,
                                    "memory", &memory);
           if (error)
           {
              instance->onError(error);
              return;
           }

           emitResourceUtilization(cpu, memory);

           // continuously get metrics on a timer based on the metrics window
           int windowSeconds = getKubernetesWindow(window);
           instance->startTimer(boost::posix_time::seconds(windowSeconds));

        },
        [=](const Error& error)
        {
            if (error.getProperty("StatusCode") == "404")
            {
               // 404 is considered an acceptable error since Kubernetes returns this
               // before a job's metrics have been collected (even if it's running)
               // simply retry
               instance->startTimer(boost::posix_time::seconds(10));
            }
            else
            {
               instance->onError(error);
            }
        });
    }, boost::bind(&KubernetesResourceUtilizationStream::onError, instance, _1));
}

void KubernetesResourceUtilizationStream::emitResourceUtilization(const std::string& cpu,
                                                                  const std::string& memory)
{
   json::Object resourceUtil;

   // convert the CPU amount to percent
   size_t index = cpu.find("m");
   if (index != std::string::npos)
   {
      // cpu is measured in millicpu, meaning 1/1000 of a full cpu
      double value = safe_convert::stringTo(cpu.substr(0, index), 0.0);

      // divide by 10 (1/1000 * 100 per cent)
      resourceUtil[ResourceUtilizationStream::Type::CpuPercent] = value / 10.0;
   }
   else
   {
      // if not measured in millicpu, we are measured in terms of fractions of a whole cpu
      double value = safe_convert::stringTo(cpu, 0.0);
      resourceUtil[ResourceUtilizationStream::Type::CpuPercent] = value * 100.0;
   }

   // convert the memory to megabytes
   boost::regex re("([\\d]+)([EPGTMK])?([i])?$");
   boost::smatch matches ;
   if (boost::regex_match(memory, matches, re))
   {
      std::string number = matches[1];
      std::string multiplierStr = matches[2];
      std::string iSuffix = matches[3];

      double memoryBytes = safe_convert::stringTo<double>(number, 0);

      if (!multiplierStr.empty())
      {
         multiplierStr += iSuffix;
         memoryBytes *= getKubernetesMultiplier(multiplierStr);
      }

      resourceUtil[ResourceUtilizationStream::Type::VirtualMemory] = memoryBytes / 1024.0 / 1024.0;
   }
   else
   {
      LOG_ERROR_MESSAGE("Could not parse Kubernetes memory usage: " + memory);
   }

   reportMetrics(resourceUtil, false);
}

void KubernetesResourceUtilizationStream::startTimer(const boost::posix_time::seconds& seconds)
{
   timer_.expires_from_now(seconds);
   timer_.async_wait(boost::bind(&KubernetesResourceUtilizationStream::onTimerCallback,
                                 boost::weak_ptr<KubernetesResourceUtilizationStream>(shared_from_this()),
                                 boost::asio::placeholders::error));
}

void KubernetesResourceUtilizationStream::onTimerCallback(
      const boost::weak_ptr<KubernetesResourceUtilizationStream>& instance, const boost::system::error_code& ec)
{
   if (ec == boost::asio::error::operation_aborted)
      return;

   // invoke instance method if pointer is still alive
   if (boost::shared_ptr<KubernetesResourceUtilizationStream> stream = instance.lock())
   {
      stream->getMetrics();
   }
}

void KubernetesResourceUtilizationStream::cleanup()
{
   timer_.cancel();
}

void KubernetesResourceUtilizationStream::onError(const Error& error)
{
   LOG_ERROR(error);

   // end the stream
   reportMetrics(json::Object(), true);
}

} // namespace kubernetes
} // namespace impls
} // namespace job_launcher
} // namespace rstudio
