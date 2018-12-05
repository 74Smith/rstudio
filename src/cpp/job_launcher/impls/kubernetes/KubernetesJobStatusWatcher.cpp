/*
 * KubernetesJobStatusWatcher.cpp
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

#include "KubernetesJobStatusWatcher.hpp"

#include <boost/date_time.hpp>

#include <core/json/RapidJsonRpc.hpp>
#include <core/SafeConvert.hpp>

#include <launcher/Util.hpp>

#include "KubernetesObjectHelpers.hpp"

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace kubernetes {

using namespace rstudio::core;
namespace json = rapid_json;

KubernetesJobStatusWatcher::KubernetesJobStatusWatcher(const JobRepositoryPtr& jobRepository,
                                                       const KubernetesApiPtr& api,
                                                       const JobStatusNotifierPtr& notifier,
                                                       unsigned int podWatchTimeoutSeconds) :
   jobRepository_(jobRepository), api_(api), notifier_(notifier),
   podWatchTimeoutSeconds_(podWatchTimeoutSeconds), numFailures_(0)
{
}

Error KubernetesJobStatusWatcher::initialize()
{
   util::debugLog([&]() { return "Starting pod watch..."; });

   boost::optional<unsigned int> timeout = boost::none;
   if (podWatchTimeoutSeconds_ != 0)
      timeout = podWatchTimeoutSeconds_;

   streamHandle_ = api_->watchPods(podWatchTimeoutSeconds_,
                                   boost::bind(&KubernetesJobStatusWatcher::onPodUpdateCallback,
                                               boost::weak_ptr<KubernetesJobStatusWatcher>(shared_from_this()),
                                               _1),
                                   boost::bind(&KubernetesJobStatusWatcher::onErrorCallback,
                                               boost::weak_ptr<KubernetesJobStatusWatcher>(shared_from_this()),
                                               _1));
   return Success();
}

void KubernetesJobStatusWatcher::onPodUpdateCallback(const boost::weak_ptr<KubernetesJobStatusWatcher>& weak,
                                                     const json::Object& podUpdate)
{
   if (boost::shared_ptr<KubernetesJobStatusWatcher> impl = weak.lock())
   {
      impl->onPodUpdate(podUpdate);
   }
}

void KubernetesJobStatusWatcher::onPodUpdate(const json::Object& podUpdate)
{
   numFailures_ = 0;
   util::debugLog([&]() { return "Received pod update"; });

   // parse the pod watch object
   std::string type;
   json::Object podObject;
   Error error = json::readObject(podUpdate,
                                  "type", &type,
                                  "object", &podObject);
   if (error)
   {
      LOG_ERROR(error);
      return;
   }

   std::string kind;
   error = json::readObject(podObject, "kind", &kind);
   if (error)
   {
      LOG_ERROR(error);
      return;
   }

   if (kind != "Pod")
   {
      LOG_WARNING_MESSAGE("Received non pod object while watching pods: " + kind +
                          ", json: " + json::write(podUpdate));
      return;
   }

   json::Object metadata, status;
   error = json::readObject(podObject,
                            "metadata", &metadata,
                            "status", &status);
   if (error)
   {
      LOG_ERROR(error);
      return;
   }

   // read pod metadata to determine which job it belongs to
   json::Object labels;
   error = json::readObject(metadata, "labels", &labels);
   if (error)
   {
      LOG_ERROR(error);
      return;
   }

   std::string jobName;
   error = json::readObject(labels, "job-name", &jobName);
   if (error)
   {
      LOG_ERROR(error);
      return;
   }

   // get the in-memory job object for this job
   // we SHOULD have it, but if we don't for some reason, fetch it
   JobPtr pJob = jobRepository_->getJobById(jobName, "*");
   if (!pJob)
   {
      // if this is a deleted event, the pod/job was deleted from the system
      // which explains why we do not have it (as we likely pruned it)
      // in this case, do not attempt to fetch it from Kubernetes since it's no longer there
      // (and we no longer want it, anyway)
      if (type == "DELETED")
         return;

      LOG_WARNING_MESSAGE("Job repo did not contain job mentioned by pod watch: " + jobName);

      SharedThis instance = shared_from_this();

      api_->getJob(jobName,
       [=](const json::Object& job)
       {
          JobPtr pJob;
          Error error = kubernetesJobObjectToJob(job, &pJob);
          if (error)
          {
             LOG_ERROR(error);
             return;
          }

          // store the fetched job in the repo
          instance->jobRepository_->insertJob(pJob);

          // reprocess this pod info
          instance->onPodUpdate(podUpdate);
       },
       [=](const Error& error)
       {
          LOG_ERROR(error);
       });

      return;
   }

   // read pod status
   std::string phase;
   error = json::readObject(status, "phase", &phase);
   if (error)
   {
      LOG_ERROR(error);
      return;
   }

   json::Array conditions;
   error = json::getOptionalParam(status, "conditions", json::Array(), &conditions);
   if (error)
   {
      LOG_ERROR(error);
   }

   json::Array containerStatuses;
   error = json::getOptionalParam(status, "containerStatuses", json::Array(), &containerStatuses);

   boost::posix_time::ptime lastUpdateTime;
   std::string statusMessage;

   for (const json::Value& val : conditions)
   {
      if (val.type() != json::ObjectType)
         continue;

      const json::Object& condition = val.get_obj();

      std::string lastTransitionTime;
      error = json::readObject(condition, "lastTransitionTime", &lastTransitionTime);
      if (error)
      {
         LOG_ERROR(error);
         return;
      }

      std::string message;
      error = json::getOptionalParam(condition, "message", std::string(), &message);
      if (error)
      {
         LOG_ERROR(error);
         return;
      }

      boost::posix_time::ptime lastTransitionPtime;
      error = kubernetesTimeToPTime(lastTransitionTime, &lastTransitionPtime);
      if (error)
      {
         LOG_ERROR(error);
         return;
      }

      if (lastUpdateTime.is_not_a_date_time() ||
          lastTransitionPtime > lastUpdateTime)
      {
         lastUpdateTime = lastTransitionPtime;
         statusMessage = message;
      }
      else if (lastTransitionPtime == lastUpdateTime)
      {
         // Kubernetes frequently sends out multiple pending statuses with the same timestamp,
         // but only one of them will contain a useful message. Check for this case to ensure
         // we get the status message
         if (!message.empty())
            statusMessage = message;
      }
   }

   boost::optional<int> exitCode;
   for (const json::Value& val : containerStatuses)
   {
      if (val.type() != json::ObjectType)
         continue;

      const json::Object& containerStatus = val.get_obj();

      json::Object state;
      error = json::readObject(containerStatus, "state", &state);
      if (error)
      {
         LOG_ERROR(error);
         return;
      }

      json::Object running, terminated;
      error = json::getOptionalParam(state, "running", json::Object(), &running);
      if (error)
      {
         LOG_ERROR(error);
         return;
      }

      error = json::getOptionalParam(state, "terminated", json::Object(), &terminated);
      if (error)
      {
         LOG_ERROR(error);
         return;
      }

      if (!running.empty())
      {
         std::string startedAt;
         error = json::readObject(running, "startedAt", &startedAt);
         if (error)
         {
            LOG_ERROR(error);
            return;
         }

         boost::posix_time::ptime startedPtime;
         error = kubernetesTimeToPTime(startedAt, &startedPtime);
         if (error)
         {
            LOG_ERROR(error);
            return;
         }

         if (lastUpdateTime.is_not_a_date_time() ||
             startedPtime > lastUpdateTime)
            lastUpdateTime = startedPtime;
      }
      else if (!terminated.empty())
      {
         int code;
         error = json::readObject(terminated,
                                  "exitCode", &code);
         if (error)
         {
            LOG_ERROR(error);
            return;
         }

         exitCode = code;

         std::string finishedAt;
         error = json::getOptionalParam(terminated, "finishedAt", std::string(), &finishedAt);
         if (error)
         {
            LOG_ERROR(error);
            return;
         }

         // get the time the container terminated - it's possible for Kubernetes to send this as null
         // if that is the case, just assume it's now
         boost::posix_time::ptime finishedPtime;
         if (!finishedAt.empty())
         {
            error = kubernetesTimeToPTime(finishedAt, &finishedPtime);
            if (error)
            {
               LOG_ERROR(error);
               return;
            }
         }
         else
         {
            finishedPtime = boost::posix_time::microsec_clock::universal_time();
         }

         if (lastUpdateTime.is_not_a_date_time() ||
             finishedPtime > lastUpdateTime)
            lastUpdateTime = finishedPtime;
      }
   }

   // update job details since we are gauranteed to get the latest snapshot
   // of the job's pod
   boost::unique_lock<boost::mutex> jobLock = pJob->lock();
   pJob->exitCode = exitCode;

   error = json::getOptionalParam(status, "hostIP", std::string(), &pJob->host);
   if (error)
   {
      LOG_ERROR(error);
      return;
   }

   // notify listeners that the job has been updated
   if (type != "DELETED")
   {
      // pass in the last update time gathered from the json payload from Kubernetes
      // as that is the true update time
      notifier_->updateJobStatus(jobLock, pJob, kubernetesPhaseToJobStatus(phase),
                                 statusMessage, lastUpdateTime);
   }
   else
   {
      // job was deleted - this was either caused by killing the job or canceling it
      // determine which it was based on the current status of the job
      const char* jobStatus = (pJob->status == Job::Status::Pending ?
                                  Job::Status::Canceled : Job::Status::Killed);
      notifier_->updateJobStatus(jobLock, pJob, jobStatus);
   }
}

void KubernetesJobStatusWatcher::onErrorCallback(const boost::weak_ptr<KubernetesJobStatusWatcher>& weak,
                                                 const core::Error& error)
{
   if (boost::shared_ptr<KubernetesJobStatusWatcher> impl = weak.lock())
   {
      impl->onError(error);
   }
   else
   {
      LOG_WARNING_MESSAGE("Error callback not invoked because instance has been freed");
   }
}

void KubernetesJobStatusWatcher::onError(const core::Error& error)
{
   // error occured - keep retrying to connect using an exponential back-off strategy
   if (error.code() != boost::asio::error::connection_reset)
   {
      LOG_ERROR(error);
   }
   else
   {
      util::debugLog([&]()
      {
         return "Pod watch connection closed";
      });
   }

   // cap the retry time at 30 seconds
   boost::posix_time::milliseconds retryTime((numFailures_ > 8) ? 30000 : ::pow(2, numFailures_) * 100);

   util::debugLog([&]()
   {
      return "Reconnecting to pod watch in " +
             safe_convert::numberToString(retryTime.total_seconds()) + " seconds";
   });

   boost::shared_ptr<boost::asio::deadline_timer> pTimer =
         boost::make_shared<boost::asio::deadline_timer>(api_->ioService());
   pTimer->expires_from_now(retryTime);
   pTimer->async_wait(boost::bind(&KubernetesJobStatusWatcher::onRetryTimerCallback,
                                  boost::weak_ptr<KubernetesJobStatusWatcher>(shared_from_this()),
                                  pTimer,
                                  boost::asio::placeholders::error));
}

void KubernetesJobStatusWatcher::
onRetryTimerCallback(const boost::weak_ptr<KubernetesJobStatusWatcher>& weak,
                     const boost::shared_ptr<boost::asio::deadline_timer>& pTimer,
                     const boost::system::error_code& ec)
{
   if (ec == boost::asio::error::operation_aborted)
      return;

   if (boost::shared_ptr<KubernetesJobStatusWatcher> impl = weak.lock())
   {
      impl->onRetryTimer(pTimer);
   }
   else
   {
      LOG_WARNING_MESSAGE("Retry timer callback not invoked because instance has been freed");
   }
}

void KubernetesJobStatusWatcher::onRetryTimer(const boost::shared_ptr<boost::asio::deadline_timer>& pTimer)
{
   // it is possible (but extremely unlikely) that this can wrap around
   // in that case, the timer will simply expire sooner and restart the exponential back-off
   // as such, do not worry about overflow
   ++numFailures_;

   // attempt to reconnect to the api
   initialize();
}

} // namespace kubernetes
} // namespace impls
} // namespace job_launcher
} // namespace rstudio
