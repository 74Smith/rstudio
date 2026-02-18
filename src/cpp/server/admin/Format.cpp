/*
 * Format.cpp
 *
 * Copyright (C) 2026 by Posit Software, PBC
 *
 */

#include <admin/Format.hpp>

#include <iostream>

#include <boost/format.hpp>
#include <boost/date_time/c_local_time_adjustor.hpp>

#include <core/DateTime.hpp>
#include <core/StringUtils.hpp>
#include <core/http/Util.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace admin {
namespace utils {

std::string formatUserLink(const std::string& username,
                           const std::string& view)
{
   boost::format fmt("<a target='_self' "
                     "href='users?user=%1%&view=%2%'>%3%</a>");
   return boost::str(fmt % core::http::util::urlEncode(username)
                         % core::http::util::urlEncode(view)
                         % core::string_utils::htmlEscape(username));
}

std::string formatString(const std::string& value)
{
   return core::string_utils::htmlEscape(value);
}

std::string formatDecimal(double value, int digits)
{
   std::string fmtStr = "%1.";
   fmtStr += safe_convert::numberToString(digits);
   fmtStr += "f";
   boost::format fmt(fmtStr);
   return boost::str(fmt % value);
}

std::string formatPercent(double value)
{
   return formatDecimal(value, 1);
}

std::string formatMB(double value)
{
   int mb = static_cast<int>(value / 1024 / 1024);
   if (mb > 1024)
   {
      double gb = (double)mb / 1024.0;
      boost::format fmt("%1.1fg");
      return boost::str(fmt % gb);
   }
   else
   {
      boost::format fmt("%1%m");
      return boost::str(fmt % mb);
   }
}

std::string formatSeconds(double value)
{
   bool negative = value < 0;
   int intValue = negative ? -value : value;
   int hours = intValue / 3600;
   int minutes = (intValue / 60) % 60;
   int seconds = intValue % 60;
   return boost::str(boost::format("%s%02d:%02d:%02d") % (negative ? "-" : "") % hours % minutes % seconds);
}

std::string formatDate(boost::posix_time::ptime date, bool includeDay)
{
   // handle no-date
   if (date.is_not_a_date_time())
      return "&mdash;";

   // build format string
   std::string fmt;
   if (includeDay)
      fmt += "%a ";
   fmt += "%b %d %I:%M %p";

   using namespace boost::posix_time;
   typedef boost::date_time::c_local_adjustor<ptime> local_adj;
   return core::date_time::format(local_adj::utc_to_local(date), fmt);
}

std::string formatDuration(boost::posix_time::time_duration duration)
{
   if (duration.ticks() == 0)
      return "&mdash;";

   std::ostringstream ostr;
   int hours = duration.hours();
   int minutes = duration.minutes();

   if (hours > 0)
      ostr << hours << " hr";

   if (minutes > 0)
   {
      if (hours > 0)
         ostr << ", ";
      ostr << minutes << " min";
   }

   if (hours < 1 && minutes < 1)
      ostr << "1 min";

   return ostr.str();
}

} // namesapce utils
} // namespace admin
} // namespace rstudio
