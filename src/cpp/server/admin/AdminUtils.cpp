/*
 * AdminUtils.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#include <admin/AdminUtils.hpp>

#include <iostream>

#include <boost/format.hpp>
#include <boost/date_time/c_local_time_adjustor.hpp>

#include <core/Error.hpp>
#include <core/FilePath.hpp>
#include <core/FileSerializer.hpp>
#include <core/DateTime.hpp>
#include <core/http/Request.hpp>
#include <core/text/TemplateFilter.hpp>

#include <monitor/rrd/RRDGraph.hpp>

#include <admin/AdminOptions.hpp>

#include <admin/AdminConstants.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace admin {
namespace utils {


core::system::ProcessSupervisor& processSupervisor()
{
   static core::system::ProcessSupervisor instance;
   return instance;
}

monitor::rrd::RRDGraph& rrdGraph()
{
   using namespace monitor::rrd;
   static RRDGraph* pInstance = NULL;
   if (pInstance == NULL)
   {
      pInstance = new RRDGraph(options().rrdRrdtoolBinary(),
                               options().rrdPath().absolutePath(),
                               &processSupervisor());
   }
   return *pInstance;
}

Error renderTemplate(const std::string& name,
                     const std::map<std::string, std::string> &vars,
                     std::ostream& os)
{
   // open input stream to template
   FilePath wwwPath = admin::options().wwwPath();
   FilePath templatePath = wwwPath.childPath("templates/" + name);
   boost::shared_ptr<std::istream> pIfs;
   Error error = templatePath.open_r(&pIfs);
   if (error)
      return error;

   try
   {
      // ensure that errors are reported with exceptions (compatible
      // with behavior of boost::iostreams::copy)
      pIfs->exceptions(std::istream::failbit | std::istream::badbit);
      os.exceptions(std::istream::failbit | std::istream::badbit);

      // create a filtered stream w/ the template filter and std::ostream
      boost::iostreams::filtering_ostream filteredStream ;
      text::TemplateFilter templateFilter(vars);
      filteredStream.push(templateFilter);
      filteredStream.push(os);

      // process the template
      boost::iostreams::copy(*pIfs, filteredStream, 128);
   }
   catch(const std::exception& e)
   {
      Error error = systemError(boost::system::errc::io_error,
                                ERROR_LOCATION);
      error.addProperty("what", e.what());
      error.addProperty("template-path", templatePath);
      return error;
   }

   return Success();
}

bool isRequestFromSuperuser(const core::http::Request& request)
{
   return request.headerValue(kAdminSuperuserHeader) == "1";
}

bool canLoginAsUser(const http::Request &request)
{
   return request.headerValue(kAdminLoginAsUserHeader) == "1";
}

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
   return core::date_time::format(
               core::date_time::timeFromSecondsSinceEpoch(value),
               "%H:%M:%S");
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

std::string importChartsHTML()
{
   std::ostringstream ostr;
   std::map<std::string,std::string> vars;
   Error error = utils::renderTemplate("charts.html", vars, ostr);
   if (error)
   {
      LOG_ERROR(error);
      return std::string();
   }
   ostr << "<script src=\"js/admin-charts.js\"></script>" << std::endl;
   return ostr.str();
}

} // namespace utils
} // namespace admin
} // namespace rstudio



