/*
 * KubernetesJobStatusWatcher.cpp
 *
 * Copyright (C) 2021 by RStudio, PBC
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

#include <core/DateTime.hpp>
#include <core/json/JsonRpc.hpp>
#include <shared_core/SafeConvert.hpp>

#include <launcher/Util.hpp>

#include "KubernetesObjectHelpers.hpp"

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace kubernetes {

using namespace rstudio::core;

namespace {

bool isFutureStatus(const std::string& currentStatus,
                    const std::string& nextStatus)
{
   if (nextStatus == Job::Status::Running ||
       nextStatus == Job::Status::Canceled)
   {
      return currentStatus == Job::Status::Pending;
   }
   else if (nextStatus == Job::Status::Finished ||
            nextStatus == Job::Status::Killed)
   {
      return currentStatus == Job::Status::Running ||
             currentStatus == Job::Status::Suspended ||
             currentStatus == Job::Status::Pending;
   }

   return false;
}

}

KubernetesJobStatusWatcher::KubernetesJobStatusWatcher(const KubernetesJobRepositoryPtr& jobRepository,
                                                       const KubernetesApiPtr& api,
                                                       const JobStatusNotifierPtr& notifier,
                                                       const JobPrunerPtr& jobPruner,
                                                       unsigned int watchTimeoutSeconds) :
   jobRepository_(jobRepository),
   api_(api),
   notifier_(notifier),
   jobPruner_(jobPruner),
   watchTimeoutSeconds_(watchTimeoutSeconds),
   podWatchFailures_(0),
   eventWatchFailures_(0),
   serviceWatchFailures_(0),
   watchId_(0),
   podWatchSyncError_(false),
   eventWatchSyncError_(false),
   serviceWatchSyncError_(false)
{
}

uint_least64_t KubernetesJobStatusWatcher::nextWatchId()
{
   return watchId_.fetch_add(1);
}

std::string KubernetesJobStatusWatcher::watchTypeToStr(WatchType type)
{
   if (type == WatchType::PodWatch)
      return "Pod";
   else if (type == WatchType::EventWatch)
      return "Event";
   else if (type == WatchType::ServiceWatch)
      return "Service";
   else
      return "Unknown";
}

Error KubernetesJobStatusWatcher::initialize()
{
   util::debugLog([&]() { return "Initializing job status watcher..."; });

   initPodWatch();
   initEventWatch();
   initServiceWatch();

   return Success();
}

void KubernetesJobStatusWatcher::initPodWatch()
{
   util::debugLog([&]() { return "Starting pod watch..."; });

   boost::optional<unsigned int> timeout = boost::none;
   if (watchTimeoutSeconds_ != 0)
      timeout = watchTimeoutSeconds_;

   boost::optional<std::string> resourceVersion;
   LOCK_MUTEX(mutex_)
   {
      if (!lastPodVersion_.empty())
         resourceVersion = lastPodVersion_;

      podStreamHandle_ = api_->watchPods(timeout,
                                         resourceVersion,
                                         boost::bind(&KubernetesJobStatusWatcher::onPodUpdateCallback,
                                                     boost::weak_ptr<KubernetesJobStatusWatcher>(shared_from_this()),
                                                     _1),
                                         boost::bind(&KubernetesJobStatusWatcher::onErrorCallback,
                                                     boost::weak_ptr<KubernetesJobStatusWatcher>(shared_from_this()),
                                                     _1, WatchType::PodWatch));
   }
   END_LOCK_MUTEX
}

void KubernetesJobStatusWatcher::initEventWatch()
{
   util::debugLog([&]() { return "Starting event watch..."; });

   boost::optional<unsigned int> timeout = boost::none;
   if (watchTimeoutSeconds_ != 0)
      timeout = watchTimeoutSeconds_;

   boost::optional<std::string> resourceVersion;
   LOCK_MUTEX(mutex_)
   {
      if (!lastEventVersion_.empty())
         resourceVersion = lastEventVersion_;

      eventStreamHandle_ = api_->watchEvents(timeout,
                                             resourceVersion,
                                             boost::bind(&KubernetesJobStatusWatcher::onEventCallback,
                                                         boost::weak_ptr<KubernetesJobStatusWatcher>(shared_from_this()),
                                                         _1),
                                             boost::bind(&KubernetesJobStatusWatcher::onErrorCallback,
                                                         boost::weak_ptr<KubernetesJobStatusWatcher>(shared_from_this()),
                                                         _1, WatchType::EventWatch));
   }
   END_LOCK_MUTEX
}

void KubernetesJobStatusWatcher::initServiceWatch()
{
   util::debugLog([&]() { return "Starting service watch..."; });

   boost::optional<unsigned int> timeout = boost::none;
   if (watchTimeoutSeconds_ != 0)
      timeout = watchTimeoutSeconds_;

   boost::optional<std::string> resourceVersion;
   LOCK_MUTEX(mutex_)
   {
      if (!lastServiceVersion_.empty())
         resourceVersion = lastServiceVersion_;

      serviceStreamHandle_ = api_->watchServices(timeout,
                                                 resourceVersion,
                                                 boost::bind(&KubernetesJobStatusWatcher::onServiceUpdateCallback,
                                                             boost::weak_ptr<KubernetesJobStatusWatcher>(shared_from_this()),
                                                             _1),
                                                 boost::bind(&KubernetesJobStatusWatcher::onErrorCallback,
                                                             boost::weak_ptr<KubernetesJobStatusWatcher>(shared_from_this()),
                                                             _1, WatchType::ServiceWatch));
   }
   END_LOCK_MUTEX
}

void KubernetesJobStatusWatcher::onPodUpdateCallback(const boost::weak_ptr<KubernetesJobStatusWatcher>& weak,
                                                     const json::Object& podUpdate)
{
   if (boost::shared_ptr<KubernetesJobStatusWatcher> impl = weak.lock())
   {
      impl->onPodUpdate(podUpdate, impl->nextWatchId());
   }
}

void KubernetesJobStatusWatcher::onEventCallback(const boost::weak_ptr<KubernetesJobStatusWatcher>& weak,
                                                 const json::Object& event)
{
   if (boost::shared_ptr<KubernetesJobStatusWatcher> impl = weak.lock())
   {
      impl->onEvent(event, impl->nextWatchId());
   }
}

void KubernetesJobStatusWatcher::onServiceUpdateCallback(const boost::weak_ptr<KubernetesJobStatusWatcher>& weak,
                                                         const json::Object& serviceUpdate)
{
   if (boost::shared_ptr<KubernetesJobStatusWatcher> impl = weak.lock())
   {
      impl->onServiceUpdate(serviceUpdate, impl->nextWatchId());
   }
}

void KubernetesJobStatusWatcher::updateJobStatus(boost::unique_lock<boost::mutex>& jobLock,
                                                 const JobPtr& pJob,
                                                 const std::string& status,
                                                 const std::string& statusMessage,
                                                 const boost::posix_time::ptime& updateTime)
{
   // because we update the job status from different concurrent streams (pods and events)
   // it is possible that a job transition could be missed in the case where
   // an event is generated for a job and is processed, but the event occurred later in time
   // than an incoming pod update for a job changing state (but we received the pod update after the event)
   //
   // in this case, we need to ensure that if a job is transitioning to a future job status
   // in the state machine, we take the update regardless of when the last update time of the job was
   // this is a valid strategy because jobs follow the following linear state machine:
   // Pending -> Running -> Finished
   //                    -> Killed
   //                   <-> Suspended -> Finished
   //                                 -> Killed
   //         -> Canceled

   util::debugLog([&]()
   {
      return std::string("Attempting to update job status: Job ID ") + pJob->id +
                         "\nCurrent status: " + pJob->status +
                         "\nNew status: " + status +
                         "\nCurrent status message: " + pJob->statusMessage +
                         "\nNew status message: " + statusMessage +
                         "\nLast update time: " + date_time::format(pJob->lastUpdateTime, date_time::kIso8601Format) +
                         "\nNew update time: " + date_time::format(updateTime, date_time::kIso8601Format);
   });

   std::string latestStatusMessage = statusMessage;
   boost::posix_time::ptime latestTime = updateTime;

   if (pJob->lastUpdateTime > updateTime)
   {
      util::debugLog([&]()
      {
         return "Last update time greater than new update time";
      });

      if (pJob->status != status)
      {
         if (isFutureStatus(pJob->status, status))
         {
            util::debugLog([&]()
            {
               return "Last update time greater than new update time, but new status is a future status";
            });

            // job is transitioning to the next state in the FSM
            // we need to update the job status, but keep the statusMessage
            // that already exists in the job (since this is due to a newer
            // event having been processed before the pod transition)
            latestStatusMessage = pJob->statusMessage;
            latestTime = pJob->lastUpdateTime;
         }
      }
   }

   // filter out status message if this is a terminal job state
   // it is possible for events to be generated after the job has finished that are no longer
   // of interest (such as the server continuing to attempt to pull images)
   // and also possible for the job to start and finish at the same second-resolution timestamp
   // which could cause events generated at that same time to be replayed continuously onto the finished job
   if (Job::Status::isTerminal(status))
      latestStatusMessage.clear();

   notifier_->updateJobStatus(jobLock, pJob, status, latestStatusMessage, latestTime);
}

void KubernetesJobStatusWatcher::setResourceVersion(const json::Object& metadata,
                                                    std::string& versionToSet)
{
   std::string resourceVersion;
   Error error = json::getOptionalParam(metadata, "resourceVersion", std::string(), &resourceVersion);
   if (error)
   {
      LOG_ERROR(error);
   }

   if (!resourceVersion.empty())
   {
      setResourceVersion(resourceVersion, versionToSet);
   }
}

void KubernetesJobStatusWatcher::setResourceVersion(const std::string& resourceVersion,
                                                    std::string& versionToSet)
{
   LOCK_MUTEX(mutex_)
   {
      versionToSet = resourceVersion;
   }
   END_LOCK_MUTEX
}

void KubernetesJobStatusWatcher::clearResourceVersion(std::string& versionToClear)
{
   LOCK_MUTEX(mutex_)
   {
      versionToClear.clear();
   }
   END_LOCK_MUTEX
}

void KubernetesJobStatusWatcher::onEvent(const json::Object& event,
                                         uint_least64_t watchId)
{
   if (handleWatchError(event, WatchType::EventWatch))
      return;

   eventWatchFailures_ = 0;
   eventWatchSyncError_ = false;

   util::debugLog([&]()
   {
      return "Received event with ID " + safe_convert::numberToString(watchId);
   });

   // parse the event watch object
   std::string type;
   json::Object eventObject;
   Error error = json::readObject(event,
                                  "object", eventObject);
   if (error)
   {
      LOG_ERROR(error);
      return;
   }

   std::string kind;
   error = json::readObject(eventObject, "kind", kind);
   if (error)
   {
      LOG_ERROR(error);
      return;
   }

   if (kind != "Event")
   {
      LOG_WARNING_MESSAGE("Received non event object while watching events: " + kind +
                          ", json: " + event.write());
      return;
   }

   json::Object metadata, involvedObject;
   std::string message, lastTimestamp;
   error = json::readObject(eventObject,
                            "metadata", metadata,
                            "involvedObject", involvedObject,
                            "message", message,
                            "lastTimestamp", lastTimestamp);
   if (error)
   {
      LOG_ERROR(error);
      return;
   }

   setResourceVersion(metadata, lastEventVersion_);

   std::string objectKind;
   error = json::readObject(involvedObject,
                            "kind", objectKind);

   if (error)
   {
      LOG_ERROR(error);
      return;
   }

   // we only care about jobs and their pods
   if (objectKind != "Job" &&
       objectKind != "Pod")
       return;

   std::string name;
   error = json::readObject(involvedObject,
                            "name", name);
   if (error)
   {
      LOG_ERROR(error);
      return;
   }

   JobPtr pJob;
   if (objectKind == "Job")
   {
      // get the in-memory job object for this job
      // we SHOULD have it, but if we don't for some reason, fetch it
      pJob = jobRepository_->getJobById(name, "*");
      if (!pJob)
      {
         util::debugLog([&](){ return "Job repo did not contain job mentioned by event watch: " + name; });

         SharedThis instance = shared_from_this();

         api_->getJob(name,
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
             instance->onEvent(event, watchId);
          },
          [=](const Error& error)
          {
             // simply debug log this error - it is a common case that we receive an old event
             // that is for a job that has long since been pruned, and the error can safely be ignored
             util::debugError(error);
          });

         return;
      }
   }
   else
   {
      pJob = jobRepository_->getJobByPod(name);
      if (!pJob)
      {
         // we do not have a job associated with this particular pod being mentioned
         // just ignore the event as it is not critically necessary information
         util::debugLog([&](){ return "Job repo did not contain pod mentioned by event watch: " + name; });
         return;
      }
   }   

   boost::posix_time::ptime lastUpdateTime;
   error = kubernetesTimeToPTime(lastTimestamp, &lastUpdateTime);
   if (error)
   {
      LOG_ERROR(error);
      return;
   }

   boost::unique_lock<boost::mutex> jobLock = pJob->lock();

   // do not process this event if it is stale
   uint_least64_t lastEventId = jobRepository_->getLastEventId(jobLock, pJob);
   if (lastEventId > watchId)
   {
      util::debugLog([&]()
      {
         return "Discarding event with ID " +
                safe_convert::numberToString(watchId) +
                " - already processed higher event with ID " +
                safe_convert::numberToString(lastEventId);
      });

      return;
   }

   // update job status message based on this event's details
   updateJobStatus(jobLock, pJob, pJob->status, message, lastUpdateTime);

   jobRepository_->setLastEventId(jobLock, pJob, watchId);
}

void KubernetesJobStatusWatcher::onPodUpdate(const json::Object& podUpdate,
                                             uint_least64_t watchId)
{
   if (handleWatchError(podUpdate, WatchType::PodWatch))
      return;

   podWatchFailures_ = 0;
   podWatchSyncError_ = false;

   util::debugLog([&]()
   {
      return "Received pod update with ID " + safe_convert::numberToString(watchId);
   });

   // parse the pod watch object
   std::string type;
   json::Object podObject;
   Error error = json::readObject(podUpdate,
                                  "type", type,
                                  "object", podObject);
   if (error)
   {
      LOG_ERROR(error);
      return;
   }

   std::string kind;
   error = json::readObject(podObject, "kind", kind);
   if (error)
   {
      LOG_ERROR(error);
      return;
   }

   if (kind != "Pod")
   {
      LOG_WARNING_MESSAGE("Received non pod object while watching pods: " + kind +
                          ", json: " + podUpdate.write());
      return;
   }

   json::Object metadata, status;
   error = json::readObject(podObject,
                            "metadata", metadata,
                            "status", status);
   if (error)
   {
      LOG_ERROR(error);
      return;
   }

   setResourceVersion(metadata, lastPodVersion_);

   // read pod metadata to determine which job it belongs to
   json::Object labels;
   std::string podName;
   error = json::readObject(metadata,
                            "labels", labels,
                            "name", podName);
   if (error)
   {
      LOG_ERROR(error);
      return;
   }

   std::string jobName;
   error = json::readObject(labels, "job-name", jobName);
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

      util::debugLog([&](){ return "Job repo did not contain job mentioned by pod watch: " + jobName; });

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
          instance->onPodUpdate(podUpdate, watchId);
       },
       [=](const Error& error)
       {
          LOG_ERROR(error);
       });

      return;
   }

   // read pod status
   std::string phase;
   error = json::readObject(status, "phase", phase);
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
      if (!val.isObject())
         continue;

      const json::Object& condition = val.getObject();

      std::string lastTransitionTime;
      error = json::getOptionalParam(condition, "lastTransitionTime", std::string(), &lastTransitionTime);
      if (error)
      {
         LOG_ERROR(error);
         return;
      }

      // if for some reason there is no lastTransitionTime field for this condition
      // then we need to skip it, as we can't determine when it became applicable
      if (lastTransitionTime.empty())
         continue;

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
      if (!val.isObject())
         continue;

      const json::Object& containerStatus = val.getObject();

      json::Object state;
      error = json::readObject(containerStatus, "state", state);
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

      if (!running.isEmpty())
      {
         std::string startedAt;
         error = json::readObject(running, "startedAt", startedAt);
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
      else if (!terminated.isEmpty())
      {
         // check for presence of a signal for indicating the exit code
         // if it exists, we return the exit code as a bash-style exit code (128 + signal #)
         // as this is a pretty widely used pattern
         int signal = 0;
         error = json::getOptionalParam(terminated, "signal", 0, &signal);
         if (error)
            LOG_ERROR(error);

         if (signal != 0)
         {
            exitCode = signal + 128;
         }
         else
         {
            int code;
            error = json::readObject(terminated,
                                     "exitCode", code);
            if (error)
            {
               LOG_ERROR(error);
               return;
            }

            exitCode = code;
         }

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

   boost::unique_lock<boost::mutex> jobLock = pJob->lock();

   // associate this job pod with the actual job object
   jobRepository_->addJobPod(jobLock, pJob, podName);

   // do not process this pod update if it is stale
   uint_least64_t lastEventId = jobRepository_->getLastPodUpdateId(jobLock, pJob);
   if (lastEventId > watchId)
   {
      util::debugLog([&]()
      {
         return "Discarding pod update with ID " +
                safe_convert::numberToString(watchId) +
                " - already processed higher pod update with ID " +
                safe_convert::numberToString(lastEventId);
      });

      return;
   }


   // update job details since we are gauranteed to get the latest snapshot
   // of the job's pod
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
      // pass in the last update time gathered from the json payload from Kubernetes as that
      // is the true update time - if one was not specified, we will just use the previously captured value
      // we cannot use our own concept of true time, because clock skew could hurt us, but passing the same
      // update time as the last update we received is not harmful (if just barely a little disingenuous)
      if (lastUpdateTime.is_not_a_date_time())
         lastUpdateTime = pJob->lastUpdateTime;
      updateJobStatus(jobLock, pJob, kubernetesPhaseToJobStatus(phase), statusMessage, lastUpdateTime);
   }
   else
   {
      // job was deleted - this was either caused by killing the job, canceling it,
      // or from it being pruned by another Kubernetes plugin
      // determine which it was based on the current status of the job
      std::string jobStatus;
      if (pJob->status == Job::Status::Pending)
         jobStatus = Job::Status::Canceled;
      else if (!Job::Status::isTerminal(pJob->status))
         jobStatus = Job::Status::Killed;

      // else - job was deleted while it was already in a terminal state
      // this means that it was likely pruned by another kubernetes plugin
      // in this case, we do not need to update the job status
      if (!jobStatus.empty())
      {
         // use the deletionTimestamp from the server for the update time
         // to prevent possible clock drift from the Kubernetes server
         std::string deletionTimestamp;
         boost::posix_time::ptime deletionTime = pJob->lastUpdateTime;
         error = json::getOptionalParam(metadata, "deletionTimestamp", std::string(), &deletionTimestamp);
         if (error)
         {
            LOG_ERROR(error);
         }
         else if (!deletionTimestamp.empty())
         {
            error = kubernetesTimeToPTime(deletionTimestamp, &deletionTime);
            if (error)
               LOG_ERROR(error);
         }

         updateJobStatus(jobLock, pJob, jobStatus, std::string(), deletionTime);
      }
   }

   // if the job is now in a terminal state, tell the pruner to
   // prune it specifically - we do this instead of relying on the
   // prune interval because in a load-balanced scenario, we ideally
   // want to prune jobs ASAP when another plugin has pruned them for consistency
   // (the scheduled pruner task is effectively a back-up catch-all)
   if (Job::Status::isTerminal(pJob->status))
      jobPruner_->scheduleJobPruning(jobLock, pJob);

   jobRepository_->setLastPodUpdateId(jobLock, pJob, watchId);
}

void KubernetesJobStatusWatcher::onServiceUpdate(const json::Object& serviceUpdate,
                                                 uint_least64_t watchId)
{
   if (handleWatchError(serviceUpdate, WatchType::ServiceWatch))
      return;

   serviceWatchFailures_ = 0;
   serviceWatchSyncError_ = false;

   util::debugLog([&]()
   {
      return "Received service update with ID " + safe_convert::numberToString(watchId);
   });

   // parse the service watch object
   std::string type;
   json::Object serviceObject;
   Error error = json::readObject(serviceUpdate,
                                  "type", type,
                                  "object", serviceObject);
   if (error)
   {
      LOG_ERROR(error);
      return;
   }

   std::string kind;
   error = json::readObject(serviceObject, "kind", kind);
   if (error)
   {
      LOG_ERROR(error);
      return;
   }

   if (kind != "Service")
   {
      LOG_WARNING_MESSAGE("Received non service object while watching services: " + kind +
                          ", json: " + serviceUpdate.write());
      return;
   }

   // if the service was deleted.write(we don't care about it as it likely indicates
   // that the job was deleted - simply ignore the update
   if (type == "DELETED")
      return;

   // get the job id from the service object
   json::Object metadata;
   error = json::readObject(serviceObject,
                            "metadata", metadata);
   if (error)
   {
      LOG_ERROR(error);
      return;
   }

   setResourceVersion(metadata, lastServiceVersion_);

   json::Object labels;
   error = json::readObject(metadata,
                            "labels", labels);
   if (error)
   {
      LOG_ERROR(error);
      return;
   }

   std::string jobName;
   error = json::readObject(labels,
                            "job-name", jobName);
   if (error)
   {
      LOG_ERROR(error);
      return;
   }

   // check to see if we have the job being referred to
   // if not, we need to fetch it
   JobPtr pJob = jobRepository_->getJobById(jobName, "*");
   if (!pJob)
   {
      util::debugLog([&](){ return "Job repo did not contain job mentioned by service watch: " + jobName; });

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

          // reprocess this service info
          instance->onServiceUpdate(serviceUpdate, watchId);
       },
       [=](const Error& error)
       {
          // simply debug log this error - it is possible that we received service info
          // for a job that has been pruned, and the error can safely be ignored
          util::debugError(error);
       });

      return;
   }

   boost::unique_lock<boost::mutex> jobLock = pJob->lock();

   // do not process this service update if it is stale
   uint_least64_t lastEventId = jobRepository_->getLastServiceUpdateId(jobLock, pJob);
   if (lastEventId > watchId)
   {
      util::debugLog([&]()
      {
         return "Discarding service update with ID " +
                safe_convert::numberToString(watchId) +
                " - already processed higher service update with ID " +
                safe_convert::numberToString(lastEventId);
      });

      return;
   }

   // update the job with the service details
   fillJobWithKubernetesServiceData(pJob, serviceObject);

   jobRepository_->setLastServiceUpdateId(jobLock, pJob, watchId);
}

void KubernetesJobStatusWatcher::onErrorCallback(const boost::weak_ptr<KubernetesJobStatusWatcher>& weak,
                                                 const core::Error& error,
                                                 WatchType type)
{
   if (boost::shared_ptr<KubernetesJobStatusWatcher> impl = weak.lock())
   {
      impl->onError(error, type, true, true);
   }
   else
   {
      LOG_WARNING_MESSAGE("Error callback for " + watchTypeToStr(type) +
                          " watch not invoked because instance has been freed");
   }
}

bool KubernetesJobStatusWatcher::handleWatchError(const json::Object& watchObj,
                                                  WatchType watchType)
{
   // check to see if this is an error object
   std::string type;
   json::Object errorObj;
   Error error = json::readObject(watchObj,
                                  "type", type,
                                  "object", errorObj);
   if (error)
   {
      LOG_ERROR(error);
   }
   else if (type == "ERROR")
   {
      bool clearResourceVersion = true;

      // we received an error object
      // if it is due to having too old of a resource version
      // then we need to set our expected resource version to Kubernetes' minimum
      int code;
      std::string message;
      error = json::readObject(errorObj,
                               "message", message,
                               "code", code);
      if (error)
      {
         LOG_ERROR(error);
      }
      else if (code == 410)
      {
         // if this is the 2nd time we've failed to connect to the watch due to the resource
         // version being too old, then we need to clear the resource version to resync - it's
         // possible that in the time it takes for us to retry the watch operation, the previously
         // reported "acceptable" version by Kubernetes is already gone, such as if this is a very
         // busy cluster - prevent the possibility of becoming stuck in an infinite loop of trying
         // to synchronize by just requesting the current status
         bool forceReset = false;
         switch (watchType)
         {

            case WatchType::PodWatch:
               forceReset = podWatchSyncError_.exchange(true);
               break;
            case WatchType::EventWatch:
               forceReset = eventWatchSyncError_.exchange(true);
               break;
            case WatchType::ServiceWatch:
               forceReset = serviceWatchSyncError_.exchange(true);
               break;
         }

         if (!forceReset)
         {
            // parse the last acceptable version from the message
            size_t pos = message.find_last_of('(');
            if (pos != std::string::npos)
            {
               std::string resourceVersion = message.substr(pos + 1, message.size() - pos - 2);

               switch (watchType)
               {
                  case WatchType::PodWatch:
                     setResourceVersion(resourceVersion, lastPodVersion_);
                     break;
                  case WatchType::EventWatch:
                     setResourceVersion(resourceVersion, lastEventVersion_);
                     break;
                  case WatchType::ServiceWatch:
                     setResourceVersion(resourceVersion, lastServiceVersion_);
                     break;
               }

               clearResourceVersion = false;
            }
         }
         else
         {
            util::debugLog([&]()
            {
               return "Clearing resource version for " + watchTypeToStr(watchType) +
                      " to prevent continued desync";
            });
         }
      }

      onError(systemError(boost::system::errc::protocol_error,
                          "Received unexpected error object from Kubernetes: " + watchObj.write(),
                          ERROR_LOCATION),
              watchType,
              clearResourceVersion,
              code != 410);

      return true;
   }

   // not an error
   return false;
}

void KubernetesJobStatusWatcher::onError(const core::Error& error,
                                         WatchType type,
                                         bool clearVersion,
                                         bool logError)
{
   std::string typeStr = watchTypeToStr(type);

   // error occured - keep retrying to connect using an exponential back-off strategy
   if (error.getCode() != boost::asio::error::connection_reset)
   {
      if (logError)
         LOG_ERROR(error);
      else
         util::debugError(error);

      if (clearVersion)
      {
         // error may have been due to a bad resource version
         // defensively clear it just in case
         switch (type)
         {
            case WatchType::PodWatch:
               clearResourceVersion(lastPodVersion_);
               break;
            case WatchType::EventWatch:
               clearResourceVersion(lastEventVersion_);
               break;
            case WatchType::ServiceWatch:
               clearResourceVersion(lastServiceVersion_);
               break;
         }
      }
   }
   else
   {
      util::debugLog([&]()
      {
         return typeStr + " watch connection closed";
      });
   }

   // cap the retry time at 5 seconds
   // also, immediately disconnect the stream to ensure that it is properly stopped before
   // attempting to reconnect to it / avoid potential threading issues where multiple streams
   // can be started at once, causing an eventual snowball effect
   unsigned int numFailures = 0;
   switch (type)
   {
      case WatchType::PodWatch:
         numFailures = podWatchFailures_;
         LOCK_MUTEX(mutex_)
         {
            podStreamHandle_.reset();
         }
         END_LOCK_MUTEX
         break;
      case WatchType::EventWatch:
         numFailures = eventWatchFailures_;
         LOCK_MUTEX(mutex_)
         {
            eventStreamHandle_.reset();
         }
         END_LOCK_MUTEX
         break;
      case WatchType::ServiceWatch:
         numFailures = serviceWatchFailures_;
         LOCK_MUTEX(mutex_)
         {
            serviceStreamHandle_.reset();
         }
         END_LOCK_MUTEX
         break;
   }
   boost::posix_time::milliseconds retryTime((numFailures > 5) ? 5000 : static_cast<int>(::pow(2, numFailures)) * 100);

   util::debugLog([&]()
   {
      return "Reconnecting to " + typeStr + " watch in " +
             safe_convert::numberToString(retryTime.total_seconds()) + " seconds";
   });

   boost::shared_ptr<boost::asio::deadline_timer> pTimer =
         boost::make_shared<boost::asio::deadline_timer>(api_->ioService());
   pTimer->expires_from_now(retryTime);
   pTimer->async_wait(boost::bind(&KubernetesJobStatusWatcher::onRetryTimerCallback,
                                  boost::weak_ptr<KubernetesJobStatusWatcher>(shared_from_this()),
                                  pTimer,
                                  boost::asio::placeholders::error,
                                  type));
}

void KubernetesJobStatusWatcher::
onRetryTimerCallback(const boost::weak_ptr<KubernetesJobStatusWatcher>& weak,
                     const boost::shared_ptr<boost::asio::deadline_timer>& pTimer,
                     const boost::system::error_code& ec,
                     WatchType type)
{
   if (ec == boost::asio::error::operation_aborted)
      return;

   if (boost::shared_ptr<KubernetesJobStatusWatcher> impl = weak.lock())
   {
      impl->onRetryTimer(pTimer, type);
   }
   else
   {
      LOG_WARNING_MESSAGE("Retry timer callback for " + watchTypeToStr(type) +
                          " watch not invoked because instance has been freed");
   }
}

void KubernetesJobStatusWatcher::onRetryTimer(const boost::shared_ptr<boost::asio::deadline_timer>& pTimer,
                                              WatchType type)
{
   // it is possible (but extremely unlikely) that incrementing the failure count can wrap around
   // in that case, the timer will simply expire sooner and restart the exponential back-off
   // as such, do not worry about overflow
   if (type == WatchType::PodWatch)
   {
      ++podWatchFailures_;
      initPodWatch();
   }
   else if (type == WatchType::EventWatch)
   {
      ++eventWatchFailures_;
      initEventWatch();
   }
   else if (type == WatchType::ServiceWatch)
   {
      ++serviceWatchFailures_;
      initServiceWatch();
   }
}

} // namespace kubernetes
} // namespace impls
} // namespace job_launcher
} // namespace rstudio
