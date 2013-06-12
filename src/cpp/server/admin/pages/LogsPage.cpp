/*
 * LogsPage.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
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

#include "LogsPage.hpp"

#include <iostream>
#include <vector>

#include <boost/regex.hpp>
#include <boost/format.hpp>
#include <boost/foreach.hpp>

#include <boost/date_time/c_local_time_adjustor.hpp>


#include <core/Error.hpp>
#include <core/FileSerializer.hpp>
#include <core/system/System.hpp>

#include <admin/AdminRouter.hpp>
#include <admin/AdminUtils.hpp>

// use bootstrap popover:
// http://twitter.github.io/bootstrap/javascript.html#popovers


/*
<tr>
<td>4:42PM</td>
<td>rserver</td>
<td>Log message</td>
<td><i class="icon-zoom-in" id="zoom1" data-content="somepopup<b>content</b>thatgoesonandonand on"></i></td>
</tr>
*/
/*
$("#zoom1").popover({placement:'left', html: true});
*/

using namespace core;

namespace admin {
namespace pages {
namespace logs {

namespace {

struct SourceReference
{
   SourceReference() : lineNumber(0) {}
   std::string filename;
   int lineNumber;
   std::string url;
};

struct LogEntry
{
   LogEntry() : id(core::system::generateShortenedUuid()) {}
   std::string id;
   boost::posix_time::ptime timestamp;
   std::string processId;
   std::string userId;
   std::string message;
   std::map<std::string,std::string> properties;
   SourceReference occurredAt;
   SourceReference loggedFrom;
};

FilePath logFilePath()
{
#if defined(__APPLE__)
   FilePath systemlogPath("/var/log/system.log");
   if (systemlogPath.exists())
      return systemlogPath;
#else
   FilePath syslogPath("/var/log/syslog");
   if (syslogPath.exists())
      return syslogPath;

   FilePath messagesPath("/var/log/messages");
   if (messagesPath.exists())
      return messagesPath;
#endif

   // no log file found
   return FilePath();
}

Error parseLog(const FilePath& logFilePath, std::vector<LogEntry>* pEntries)
{
   // read lines of log file
   std::vector<std::string> lines;
   Error error = core::readStringVectorFromFile(logFilePath, &lines);
   if (error)
      return error;

   // look for our log entries
   boost::regex re(
      "^.*?((?:rserver|rsession)[^\\[]*\\[\\d+\\])(?: <\\w+>)?\\:(.*)");
   BOOST_FOREACH(const std::string& line, lines)
   {
      boost::smatch match;
      if (boost::regex_match(line, match, re))
      {
         //std::cerr << match[1] << std::endl;
      }
   }


   return Success();
}

std::string logEntryDate(const boost::posix_time::ptime& timestamp)
{
   // convert to local time
   using namespace boost::posix_time;
   boost::posix_time::ptime localTime =
         boost::date_time::c_local_adjustor<ptime>::utc_to_local(timestamp);

   // facet for date (construct w/ a_ref == 1 so we manage memory)
   time_facet dateFacet(1);
   dateFacet.format("%b %d %H:%M:%S");

   // output and return the date
   std::ostringstream dateStream;
   dateStream.imbue(std::locale(dateStream.getloc(), &dateFacet));
   dateStream << localTime;
   return dateStream.str();
}

std::string htmlForEntry(const LogEntry& logEntry)
{
   boost::format fmt(
      "<tr>"
      "<td>%1%</td>"
      "<td>%2%</td>"
      "<td>%3%</td>"
      "<td><i class=\"icon-zoom-in\" id=\"%4%\""
            " data-content=\"%5%\"></i></td>"
      "</tr>"
   );

   return boost::str(fmt % logEntryDate(logEntry.timestamp)
                         % logEntry.processId
                         % logEntry.message
                         % logEntry.id
                         % "some popup content");
}

std::string jsForEntry(const LogEntry& logEntry)
{
   boost::format fmt("$('#%1%').popover({placement:'left', html: true});");
   return boost::str(fmt % logEntry.id);
}


Error renderLogs(std::ostream& ostr)
{
   // logs template
   const char * const kLogsTemplate = "pages/logs.html";

   // determine log file path -- bail if it's not found
   FilePath logPath = logFilePath();
   if (logPath.empty())
   {
      std::map<std::string,std::string> vars;
      vars["log_file"] = "(No system log file found)";
      vars["log_entries"] = "";
      vars["log_entries_js"] = "";
      return utils::renderTemplate(kLogsTemplate, vars, ostr);
   }

   // parse log
   std::vector<LogEntry> entries;
   Error error = parseLog(logFilePath(), &entries);
   if (error)
      return error;

   // generate html and js for log entries
   std::ostringstream htmlOstr, jsOstr;
   BOOST_FOREACH(const LogEntry& entry, entries)
   {
      htmlOstr << htmlForEntry(entry) << std::endl;
      jsOstr << jsForEntry(entry) << std::endl;
   }

   // render template
   std::map<std::string,std::string> vars;   
   vars["log_file"] = logFilePath().absolutePath();
   vars["log_entries"] = htmlOstr.str();
   vars["log_entries_js"] = jsOstr.str();
   return utils::renderTemplate(kLogsTemplate, vars, ostr);
}

} // anonymous namespace

Error initialize()
{
   admin::addPageHandler("logs", renderLogs);

   return Success();
}

} // namespace logs
} // namespace pages
} // namespace admin
