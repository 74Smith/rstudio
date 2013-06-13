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
#include <boost/algorithm/string/split.hpp>
#include <boost/algorithm/string/join.hpp>

#include <core/Error.hpp>
#include <core/FileSerializer.hpp>
#include <core/system/System.hpp>
#include <core/StringUtils.hpp>

#include <admin/AdminRouter.hpp>
#include <admin/AdminUtils.hpp>
#include <admin/AdminOptions.hpp>

using namespace core;

namespace admin {
namespace pages {
namespace logs {

namespace {

struct LogEntry
{
   LogEntry() : id(core::system::generateShortenedUuid()) {}
   std::string id;
   std::string message;
   std::string location;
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

bool isProSourceLocation(const std::string& loc)
{
   return boost::algorithm::starts_with(loc, "monitor/") ||
          boost::algorithm::starts_with(loc, "server/admin") ||
          boost::algorithm::starts_with(loc, "server/google_auth") ||
          boost::algorithm::starts_with(loc, "server/launcher") ||
          boost::algorithm::starts_with(loc, "server/metrics") ||
          boost::algorithm::starts_with(loc, "server/monitor") ||
          boost::algorithm::starts_with(loc, "server/nginx") ||
          boost::algorithm::starts_with(loc, "server/ServerAdmin") ||
          boost::algorithm::starts_with(loc, "server/ServerLauncher") ||
          boost::algorithm::starts_with(loc, "server/ServerAdmin") ||
          boost::algorithm::starts_with(loc, "server/ServerMainOverlay") ||
          boost::algorithm::starts_with(loc, "server/ServerMonitor") ||
          boost::algorithm::starts_with(loc, "server/ServerNginx") ||
          boost::algorithm::starts_with(loc, "server/ServerOptionsOverlay") ||
          boost::algorithm::starts_with(loc, "server/ServerProcessMonitor");
}

std::string locationAsHtml(const std::string& location)
{
   // first split on semicolon
   std::vector<std::string> locations;
   boost::algorithm::split(locations, location, boost::is_any_of(";"));

   // html format for plain text references
   boost::format plainFmt("<div>%1%</div>");

   // html format for location references
   boost::format linkedFmt(
       "<div>"
         "%1%: <a href='https://github.com/rstudio/rstudio/blob/%2%/%3%#L%4%' "
                  "target='_blank'>%5%</a>"
       "</div>"
   );

   // html stream
   std::ostringstream ostr;

   // look for location references
   boost::regex re(
     "^\\s*(LOGGED FROM|OCCURRED AT):.*?/rstudio-pro/src/cpp/([^:]+):(\\d+)");
   BOOST_FOREACH(const std::string& loc, locations)
   {
      // format html
      std::string html;
      using namespace string_utils;
      boost::smatch match;
      if (boost::regex_match(loc, match, re) && !isProSourceLocation(match[2]))
      {
         html = boost::str(linkedFmt
                 % htmlEscape(match[1], true)
                 % admin::options().upstreamVersion()
                 % (std::string("src/cpp/") + htmlEscape(match[2], true))
                 % htmlEscape(match[3], true)
                 % htmlEscape(match[2], true)
         );
      }
      else
      {
         html = boost::str(plainFmt % htmlEscape(loc));
      }

      // append to stream
      ostr << html << std::endl;
   }

   // if there were no locations found then return the original location text
   std::string html = ostr.str();
   if (!html.empty())
      return html;
   else
      return string_utils::htmlEscape(location);
}

Error readLog(const FilePath& logFilePath, std::vector<std::string>* pLines)
{
   // read lines of log file
   Error error = core::readStringVectorFromFile(logFilePath, pLines);
   if (error)
      return error;

   // reverse to show most recent first
   std::reverse(pLines->begin(), pLines->end());

   return Success();

}

Error parseLog(const FilePath& logFilePath, std::vector<LogEntry>* pEntries)
{
   // read lines of log file
   std::vector<std::string> lines;
   Error error = readLog(logFilePath, &lines);
   if (error)
      return error;

   // look for our log entries
   boost::regex re("(^.*?(?:rserver|rsession|rpostback)[^\\[]*\\[\\d+\\]"
                   "(?: <\\w+>)?\\:[^;]+);(.*)");
   BOOST_FOREACH(const std::string& line, lines)
   {
      boost::smatch match;
      if (boost::regex_match(line, match, re))
      {
         // skip if this is a CLIENT ERROR
         if (line.find("CLIENT ERROR") != std::string::npos)
            continue;

         // convert newlines back then trim
         using namespace boost::algorithm;
         std::string message = string_utils::htmlEscape(match[1]);
         replace_all(message, "|||", "<br/>");
         trim(message);

         // entry to return
         LogEntry entry;
         entry.message = message;
         entry.location = locationAsHtml(match[2]);
         pEntries->push_back(entry);
      }
   }


   return Success();
}

std::string htmlForEntry(const LogEntry& logEntry)
{
   boost::format fmt(
    "<tr>"
      "<td>"
         "<div>%1%</div>"
         "<div id=\"%2%\" class=\"collapse\">%3%</div>"
      "</td>"
      "<td>"
        "<i class=\"icon-chevron-down\" "
           "data-toggle=\"collapse\" "
           "data-target=\"#%2%\"></i>"
      "</td>"
    "</tr>"
   );

   return boost::str(fmt % logEntry.message
                         % (logEntry.id + "_location")
                         % logEntry.location);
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
      vars["caption"] = "(No system log file found)";
      vars["log_entries"] = "";
      vars["log_entries_js"] = "";
      return utils::renderTemplate(kLogsTemplate, vars, ostr);
   }

   // parse log
   std::vector<LogEntry> entries;
   Error error = parseLog(logFilePath(), &entries);
   if (error)
      return error;

   // generate html for log entries
   std::ostringstream htmlOstr;
   BOOST_FOREACH(const LogEntry& entry, entries)
   {
      htmlOstr << htmlForEntry(entry) << std::endl;
   }

   // render template
   std::map<std::string,std::string> vars;   
   vars["caption"] = "RStudio messages from " + logFilePath().absolutePath();
   vars["log_entries"] = htmlOstr.str();
   return utils::renderTemplate(kLogsTemplate, vars, ostr);
}

void viewFullLogHandler(const http::Request& request,
                        http::Response* pResponse)
{
   // read lines of log file
   std::vector<std::string> lines;
   Error error = readLog(logFilePath(), &lines);
   if (error)
   {
      pResponse->setError(http::status::NotFound, error.summary());
      return;
   }

   // rejoin them
   std::string logFile = boost::algorithm::join(lines, "\n");

   pResponse->setContentType("text/plain");
   pResponse->setCacheableBody(logFile, request);
}

} // anonymous namespace

Error initialize()
{
   // page handler for logs admin page
   admin::addPageHandler("logs", renderLogs);

   // handler for view full log
   admin::addBlockingHandler("view-full-log", viewFullLogHandler);

   return Success();
}

} // namespace logs
} // namespace pages
} // namespace admin
