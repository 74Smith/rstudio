/*
 * JobStatusNotifier.hpp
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

#ifndef LAUNCHER_IMPLS_JOB_STATUS_NOTIFIER_HPP
#define LAUNCHER_IMPLS_JOB_STATUS_NOTIFIER_HPP

// explicitly use Boost.Signals2 here as we require
// thread safety (something not provided by Boost.Signals)
#ifdef RSTUDIO_BOOST_SIGNALS_VERSION
# undef RSTUDIO_BOOST_SIGNALS_VERSION
#endif
#define RSTUDIO_BOOST_SIGNALS_VERSION 2

#include <map>

#include <boost/function.hpp>
#include <boost/thread/mutex.hpp>

#include <core/BoostSignals.hpp>

#include <impls/Job.hpp>

namespace rstudio {
namespace job_launcher {
namespace impls {

typedef boost::function<void(JobPtr)> JobStatusNotificationFunc;
typedef boost::function<void(const boost::unique_lock<boost::mutex>&, JobPtr)> JobPersistenceFunc;

class JobStatusNotifier : public boost::enable_shared_from_this<JobStatusNotifier>
{
public:
   JobStatusNotifier(JobPersistenceFunc func = JobPersistenceFunc()) : persistenceFunc_(func) {}

   class Subscription
   {
   public:
      virtual ~Subscription();

   private:
      Subscription(const boost::weak_ptr<JobStatusNotifier>& parent,
                   const std::string& jobId,
                   const RSTUDIO_BOOST_CONNECTION& con) :
         parent_(parent), jobId_(jobId), connection_(con) {}
      boost::weak_ptr<JobStatusNotifier> parent_;
      std::string jobId_;
      RSTUDIO_BOOST_CONNECTION connection_;

      friend class JobStatusNotifier;
   };

   typedef boost::shared_ptr<Subscription> SubscriptionHandle;

   SubscriptionHandle subscribeToAll(const JobStatusNotificationFunc& func);
   SubscriptionHandle subscribeToJob(const std::string& jobId,
                                     const JobStatusNotificationFunc& func);

   void updateJobStatus(
         boost::unique_lock<boost::mutex>& jobLock,
         JobPtr job,
         const std::string& jobStatus,
         const std::string& statusMessage = std::string(),
         boost::posix_time::ptime invocationTime = boost::posix_time::microsec_clock::universal_time());

private:
   boost::weak_ptr<JobStatusNotifier> me() { return boost::weak_ptr<JobStatusNotifier>(shared_from_this()); }

   JobPersistenceFunc persistenceFunc_;

   // note: signals2 is thread-safe, so invocations on the signals do not need to be locked
   typedef RSTUDIO_BOOST_SIGNAL<void(JobPtr)> JobStatusSignal;
   typedef std::map<std::string, JobStatusSignal> JobSignalMap;

   JobStatusSignal subscribeAllSignal_;
   JobSignalMap jobSignalMap_;

   boost::mutex mutex_;

   friend class Subscription;
};

typedef boost::shared_ptr<JobStatusNotifier> JobStatusNotifierPtr;

} // namespace impls
} // namespace job_launcher
} // namespace rstudio

#endif // LAUNCHER_IMPLS_JOB_STATUS_NOTIFIER_HPP
