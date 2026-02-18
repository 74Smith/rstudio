/*
 * Format.hpp
 *
 * Copyright (C) 2026 by Posit Software, PBC
 *
 */

#ifndef SERVER_ADMIN_FORMAT_HPP
#define SERVER_ADMIN_FORMAT_HPP

#include <iosfwd>
#include <string>
#include <map>

#include <shared_core/SafeConvert.hpp>
#include <boost/date_time/posix_time/posix_time.hpp>

namespace rstudio {
namespace admin {
namespace utils {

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

} // namesapce utils
} // namespace admin
} // namespace rstudio

#endif // SERVER_ADMIN_FORMAT_HPP
