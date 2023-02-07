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

#include <server_core/ServerDatabase.hpp>

#include <server/auth/ServerAuthHandler.hpp>
#include <server/ServerOptions.hpp>

using namespace rstudio::server::metrics;

namespace rstudio {
namespace server {
namespace overlay {
namespace metrics {

namespace {

// Report active users from the database on a just-in-time basis, rather than
// trying to keep track of them elsewhere as a freestanding metric.
class ActiveUsersMetric : public prometheus::Collectable {
public:
  ActiveUsersMetric() :
     metricName_(prefix() + "license_active_users"),
     dbTimeout_(boost::posix_time::seconds(server::options().dbConnectionTimeout()))
  {
  }

  std::vector<prometheus::MetricFamily> Collect() const override
  {
     boost::shared_ptr<core::database::IConnection> connection;
     if (!server_core::database::getConnection(dbTimeout_, &connection))
     {
        // There's not much information gained by logging an error here, so we suppress
        // the metric in that situation rather than giving stale information.
        return {};
     }

     size_t numActiveUsers = 0;
     core::Error error = server::auth::handler::getNumActiveUsers(connection, &numActiveUsers);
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
  const boost::posix_time::time_duration dbTimeout_;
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

   return core::Success();
}

} // namespace metrics
} // namespace overlay
} // namespace server
} // namespace rstudio
