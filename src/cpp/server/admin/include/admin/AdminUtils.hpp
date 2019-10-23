/*
 * AdminUtils.hpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#ifndef SERVER_ADMIN_UTILS_HPP
#define SERVER_ADMIN_UTILS_HPP

#include <iosfwd>
#include <string>
#include <map>

#include <shared_core/SafeConvert.hpp>
#include <core/system/Process.hpp>

namespace rstudio {
namespace core {
   class Error;
   namespace http {
      class Request;
      class AsyncConnection;
   }
}
}

namespace rstudio {
namespace monitor {
namespace rrd {
   class RRDGraph;
}
}
}

namespace rstudio {
namespace admin {
namespace utils {

core::system::ProcessSupervisor& processSupervisor();

monitor::rrd::RRDGraph& rrdGraph();

bool isRequestFromSuperuser(const core::http::Request& request);

bool canLoginAsUser(const core::http::Request& request);

std::string formatUserLink(const std::string& username,
                           const std::string& view = "stats");

std::string formatString(const std::string& value);

template<typename N>
std::string formatNumber(N value)
{
   return core::safe_convert::numberToString(value);
}

std::string formatDecimal(double value, int digits);
std::string formatPercent(double value);
std::string formatMB(double value);
std::string formatSeconds(double value);
std::string formatDate(boost::posix_time::ptime date, bool includeDay=true);
std::string formatDuration(boost::posix_time::time_duration duration);

std::string importChartsHTML();

void licenseUsageHandler(boost::shared_ptr<core::http::AsyncConnection> pConnection);

} // namesapce utils
} // namespace admin
} // namespace rstudio

#endif // SERVER_ADMIN_UTILS_HPP

