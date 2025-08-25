/*
 * ServerMetricsOverlay.cpp
 *
 * Copyright (C) 2023 by Posit Software, PBC
 *
 * Unless you have received this program directly from Posit Software pursuant
 * to the terms of a commercial license agreement with Posit Software, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

#include "ServerMetrics.hpp"

#include <prometheus/gauge.h>

#include <boost/date_time/posix_time/conversion.hpp>

#include <core/activation/Activation.hpp>
#include <core/OneShotCommand.hpp>

#include <server_core/launcher/LauncherConstants.hpp>
#include <server_core/sessions/ActiveSessions.hpp>
#include <server_core/ServerDatabase.hpp>

#include <server/auth/ServerAuthHandler.hpp>
#include <server/auth/ServerAuthHandlerOverlay.hpp>
#include <server/ServerOptions.hpp>
#include <server/ServerScheduler.hpp>

#include "ServerJobLauncher.hpp"

using namespace rstudio::server::metrics;

namespace rstudio {
namespace server {
namespace metrics {
namespace overlay {


const unsigned kMetricsPollIntervalSeconds = 10;

namespace {

// Report active users from the database on a just-in-time basis, rather than
// trying to keep track of them elsewhere as a freestanding metric.
class ActiveUsersMetric : public prometheus::Collectable {
public:
  ActiveUsersMetric() :
     metricName_(prefix() + "license_active_users")
  {
  }

  std::vector<prometheus::MetricFamily> Collect() const override
  {
     size_t numActiveUsers = 0;
     core::Error error;
     std::tie(numActiveUsers, error) = server::auth::handler::overlay::getActiveUserCount();
     if (error)
     {
        // As above; suppress the metric rather than give stale information.
        return {};
     }

     // Build up a gauge metric "by hand".
     prometheus::ClientMetric metric;
     metric.gauge.value = numActiveUsers;
     prometheus::MetricFamily family;
     family.name = metricName_;
     family.help = "Named users actually consuming the user seats available under this node's product license.";
     family.type = prometheus::MetricType::Gauge;
     family.metric = { metric };
     return { family };
  }
private:
  const std::string metricName_;
};

class SessionMetrics;
boost::shared_ptr<SessionMetrics> s_pSessionMetrics;

class SessionMetrics : public prometheus::Collectable {
public:
   SessionMetrics() :
      sessionsMetricName_(prefix() + "sessions"),
      seenMetricName_(prefix() + "last_active_session_time")
   {
   }

   void reportSessionMetricsFromLauncherData(const std::vector<rstudio::job_launcher::impls::JobPtr>& jobs)
   {
      LOCK_MUTEX(mutex_)
      {
         sessions_.clear();
         int activeCount = 0;
         for (const auto& job : jobs)
         {
            std::string sessionEditor = job_launcher::getEditorFromJob(job);

            if (sessionEditor.empty())
               continue;

            // TODO: This will not identify RStudio Pro sessions that are
            // suspended, nor will it identify sessions with nonzero exit codes
            // -- both of which are generally helpful to know about.
            prometheus::Labels labels = {
              {"cluster", job->cluster},
              {"status", job->status},
              {"type", sessionEditor},
            };
            sessions_[labels] += 1;

            if (job->status == "Running" || job->status == "Pending")
            {
               activeCount += 1;
            }
         }
         if (activeCount > 0)
         {
            seen_ = std::time(NULL);
         }
      }
      END_LOCK_MUTEX
   }

   bool poll()
   {
      if (job_launcher::launcherSessionsEnabled(false))
      {
         std::vector<std::string> fields = {"cluster", "user", "status", "tags"};

         auto onComplete = [=](const std::vector<rstudio::job_launcher::impls::JobPtr>& jobs)
         {
            reportSessionMetricsFromLauncherData(jobs);
            scheduleSessionMetricsPoll();
         };

         auto onError = [](const core::Error& error)
         {
            LOG_ERROR(error);
         };
         server::job_launcher::launcherClient()->getJobs(fields, {}, {},
                                                         options().serverUser(),
                                                         onComplete, onError);
      }
      else
      {
         // Without Launcher, we have more limited information: we only support R
         // sessions, and we only know how many are actually running.
         std::vector<server_core::sessions::SessionInfo> sessionInfos;
         core::Error error = server_core::sessions::getActiveSessions(&sessionInfos);
         if (error)
         {
            LOG_ERROR(error);
            return true; // retry later
         }

         LOCK_MUTEX(mutex_)
         {
            for(const auto& sessionInfo : sessionInfos)
            {
               // Get the user's guid
               std::string guid;
               namespace ah = auth::handler;
               boost::shared_ptr<ah::UserSession> userSession = ah::UserSession::getOrCreateUserSession(sessionInfo.username);
               if (userSession)
               {
                  guid = userSession->guid();
               }
               else
               {
                  LOG_ERROR_MESSAGE( "Unable to create user session for: '" + sessionInfo.username + "' No statistics recorded for session status gauge.");
                  continue;
               }

               prometheus::Labels labels = {
                  {"cluster", "none"},
                  {"status", "Running"},
                  {"type", "rstudio-pro"},
                  {"user_guid", guid}
               };

               sessions_[labels] += 1;
            }

            if (sessionInfos.size() > 0)
            {
               seen_ = std::time(NULL);
            }
         }
         END_LOCK_MUTEX

         scheduleSessionMetricsPoll();
      }

      return true;
   }

   std::vector<prometheus::MetricFamily> Collect() const override
   {
      prometheus::MetricFamily sessionFamily;
      sessionFamily.name = sessionsMetricName_;
      sessionFamily.help = "Workbench sessions, by status.";
      sessionFamily.type = prometheus::MetricType::Gauge;

      prometheus::MetricFamily seenFamily;
      seenFamily.name = seenMetricName_;
      seenFamily.help = "Timestamp for the last-known active Workbench session.";
      seenFamily.type = prometheus::MetricType::Gauge;

      LOCK_MUTEX(mutex_)
      {
        for (const auto& it : sessions_)
        {
           prometheus::ClientMetric cm;
           cm.gauge.value = it.second;
           for (const auto& label : it.first)
           {
              cm.label.push_back({label.first, label.second});
           }
           sessionFamily.metric.push_back(cm);
        }
        prometheus::ClientMetric cm;
        cm.gauge.value = seen_;
        seenFamily.metric.push_back(cm);
      }
      END_LOCK_MUTEX
      return { sessionFamily, seenFamily };
   }

   void scheduleSessionMetricsPoll()
   {
      auto sessionMetricsPollCommand = boost::make_shared<core::OneShotCommand>(
         [sessionMetrics = s_pSessionMetrics]()
         {
            return sessionMetrics->poll();
         },
         boost::posix_time::seconds(kMetricsPollIntervalSeconds));
      server::scheduler::addCommand(sessionMetricsPollCommand);
   }

private:
   std::unordered_map<prometheus::Labels, int, prometheus::detail::LabelHasher> sessions_;
   std::time_t seen_ = 0;
   const std::string sessionsMetricName_;
   const std::string seenMetricName_;
   mutable boost::mutex mutex_;
};

class LauncherMetrics;
boost::shared_ptr<LauncherMetrics> s_pLauncherMetrics;

class LauncherMetrics
{
public:
   bool poll()
   {
      auto onComplete = [=](const std::string & metricsAsText)
      {
         LOCK_MUTEX(mutex_)
         {
            metricsAsText_ = metricsAsText;
         }
         END_LOCK_MUTEX

         scheduleLauncherMetricsPoll();
      };

      auto onError = [](const core::Error& error)
      {
         LOG_ERROR(error);
      };

      core::Error error = server::job_launcher::launcherClient()->getMetrics(options().serverUser(), onComplete, onError);
      if( error != core::Success() )
      {
         LOG_ERROR(error);
      }

      return true;
   }

   const std::string GetMetrics() const
   {
      LOCK_MUTEX(mutex_)
      {
         return metricsAsText_;
      }
      END_LOCK_MUTEX

      return std::string();
   }

   void scheduleLauncherMetricsPoll()
   {
      auto launcherMetricsPollCommand = boost::make_shared<core::OneShotCommand>(
         [launcherMetrics = s_pLauncherMetrics]()
         {
            return launcherMetrics->poll();
         },
         boost::posix_time::seconds(kMetricsPollIntervalSeconds));
      server::scheduler::addCommand(launcherMetricsPollCommand);
   }

private:
   mutable boost::mutex mutex_; // Protects m_metricsAsText, because the polling may occur on a differet thread
   std::string metricsAsText_;
};


} // anonymous namespace

core::Error initialize()
{
   prometheus::BuildGauge()
      .Name(prefix() + "license_expiry")
      .Help("Timestamp for when this node's product license expires.")
      .Register(*registry())
      .Add({}, boost::posix_time::to_time_t(core::activation::expiration()));

   prometheus::BuildGauge()
      .Name(prefix() + "license_user_seats")
      .Help("Named users available under this node's product license.")
      .Register(*registry())
      .Add({}, core::activation::users());

   registerCollector(boost::make_shared<ActiveUsersMetric>());

   // Session Metrics Init
   s_pSessionMetrics.reset(new SessionMetrics());
   registerCollector(s_pSessionMetrics);
   s_pSessionMetrics->scheduleSessionMetricsPoll();

   // Launcher Metrics Init
   if(job_launcher::launcherSessionsEnabled(false))
   {
      s_pLauncherMetrics.reset(new LauncherMetrics());
      s_pLauncherMetrics->scheduleLauncherMetricsPoll();
   }

   return core::Success();
}

void appendOverlayData(std::stringstream & out)
{
   out << s_pLauncherMetrics->GetMetrics();
}

} // namespace overlay
} // namespace metrics
} // namespace server
} // namespace rstudio
