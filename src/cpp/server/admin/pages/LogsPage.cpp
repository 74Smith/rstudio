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
#include <boost/make_shared.hpp>
#include <boost/algorithm/string/split.hpp>
#include <boost/algorithm/string/join.hpp>

#include <core/Error.hpp>
#include <core/FileSerializer.hpp>
#include <core/system/System.hpp>
#include <core/StringUtils.hpp>
#include <core/json/Json.hpp>

#include <monitor/MonitorConstants.hpp>

#include <admin/AdminRouter.hpp>
#include <admin/AdminUtils.hpp>
#include <admin/AdminOptions.hpp>
#include <admin/utils/TableDataSource.hpp>

using namespace core;

namespace admin {
namespace pages {
namespace logs {

namespace {
FilePath currentLogFilePath()
{
   return options().logPath().childPath(kMonitorLogFileStem ".log");
}

FilePath rotatedLogFilePath()
{
   return options().logPath().childPath(kMonitorLogFileStem ".rotated.log");
}

Error readLogFile(const FilePath& logFilePath, std::vector<std::string>* pLines)
{
   if (logFilePath.exists())
      return core::readStringVectorFromFile(logFilePath, pLines);
   else
      return Success();
}

void readLogFiles(std::vector<std::string>* pLogEntries)
{
   // read the logs
   std::vector<std::string> entries;
   Error error = readLogFile(currentLogFilePath(), &entries);
   if (error)
      LOG_ERROR(error);
   error = readLogFile(rotatedLogFilePath(), pLogEntries);
   if (error)
      LOG_ERROR(error);

   // combine the vectors together then reverse them
   pLogEntries->insert(pLogEntries->end(), entries.begin(), entries.end());
   std::reverse(pLogEntries->begin(), pLogEntries->end());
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

std::string messageAsHtml(const std::string& message)
{
   std::string messageHTML = string_utils::htmlEscape(message);
   return boost::algorithm::replace_all_copy(messageHTML, "|||", "<br/>");
}

std::string cppLocationAsHtml(const std::string& location)
{
   // first split on semicolon
   std::vector<std::string> locations;
   boost::algorithm::split(locations, location, boost::is_any_of(";"));

   // html format for plain text references
   boost::format plainFmt("<div>%1%: %2%@%3%#%4%</div>");

   // html format for location references
   boost::format linkedFmt(
       "<div>"
         "%1%: <a href='https://github.com/rstudio/rstudio/blob/%2%/%3%#L%5%' "
                  "target='_blank'>%4%@%6%#%7%</a>"
       "</div>"
   );

   // html stream
   std::ostringstream ostr;

   // look for location references
   boost::regex re(
     "^\\s*(LOGGED FROM|OCCURRED AT):([^\\(]+).*?/src/cpp/([^:]+):(\\d+)");
   BOOST_FOREACH(const std::string& loc, locations)
   {
      // format html
      std::string html;
      using namespace string_utils;
      boost::smatch match;
      if (boost::regex_match(loc, match, re))
      {
         // eliminate qualifiers for function name
         std::string functionName = match[2];
         size_t qualPos = functionName.rfind("::");
         if (qualPos != std::string::npos)
            functionName = functionName.substr(qualPos + 2);

         if (!isProSourceLocation(match[3]))
         {
            html = boost::str(linkedFmt
                     % htmlEscape(match[1])
                     % htmlEscape(admin::options().upstreamVersion(), true)
                     % (std::string("src/cpp/") + htmlEscape(match[3], true))
                     % htmlEscape(functionName)
                     % htmlEscape(match[4], true)
                     % htmlEscape(match[3])
                     % htmlEscape(match[4]));
         }
         else
         {
            html = boost::str(plainFmt %
                              htmlEscape(match[1]) %
                              htmlEscape(functionName) %
                              htmlEscape(match[3]) %
                              htmlEscape(match[4]));
         }

         // append to stream
         ostr << html << std::endl;
      }
   }

   // if there were no locations found then return the original location text
   std::string html = ostr.str();
   if (!html.empty())
      return html;
   else
      return string_utils::htmlEscape(location);
}

std::string gwtLocationAsHtml(const std::string& location)
{
   // first split on |||
   using namespace boost::algorithm;
   using namespace string_utils;
   std::vector<std::string> lines;
   split(lines, location, is_any_of("|||"), token_compress_on);

   // remove initial empty line
   if (!lines.empty() && lines[0].empty())
      lines.erase(lines.begin());

   // look for linkable lines
   boost::regex re("^(org/rstudio/.*?)#(\\d+)\\:\\:(.*)$");
   boost::format linkedFmt(
    "<a href='https://github.com/rstudio/rstudio/blob/%1%/src/gwt/src/%2%#L%3%'"
    " target='_blank'>%4%</a>"
   );
   std::ostringstream ostr;
   BOOST_FOREACH(const std::string& line, lines)
   {
      boost::smatch match;
      if (boost::regex_match(line, match, re))
      {
         ostr << boost::str(linkedFmt
                   % htmlEscape(admin::options().upstreamVersion(), true)
                   % htmlEscape(match[1], true)
                   % htmlEscape(match[2], true)
                   % htmlEscape(line));
      }
      else
      {
         // passthrough
         ostr << htmlEscape(line);
      }

      ostr << "<br/>";
   }

   // return html
   return ostr.str();
}

struct LogEntry
{
   LogEntry() : id(core::system::generateShortenedUuid()) {}
   bool empty() const { return timestamp.empty(); }
   std::string id;
   std::string timestamp;
   std::string program;
   std::string message;
   std::string location;
};

std::string locationAsHtml(const LogEntry& logEntry)
{
   if (boost::algorithm::starts_with(logEntry.message, "CLIENT EXCEPTION"))
      return gwtLocationAsHtml(logEntry.location);
   else
      return cppLocationAsHtml(logEntry.location);
}

LogEntry parseLogEntry(const std::string& line)
{
   LogEntry entry;

   boost::regex re("^(.*?)\\[([^\\]]+)\\]([^;]+);(.*)");
   boost::smatch match;
   if (boost::regex_match(line, match, re))
   {
      // timestamp and program
      using namespace boost::algorithm;

      entry.timestamp = match[1];
      trim(entry.timestamp);
      entry.program = match[2];
      trim(entry.program);
      entry.message = match[3];
      trim(entry.message);
      entry.location = match[4];
      trim(entry.location);
   }

   return entry;
}

std::string htmlForEntry(const LogEntry& logEntry)
{
   boost::format fmt(
      "<div><strong>%1%</strong> [%2%] %3%</div>"
      "<div>%4%</div>"
   );

   return boost::str(fmt % string_utils::htmlEscape(logEntry.timestamp)
                         % string_utils::htmlEscape(logEntry.program)
                         % messageAsHtml(logEntry.message)
                         % locationAsHtml(logEntry));

}

void viewFullLogHandler(const http::Request& request, http::Response* pResponse)
{
   // read log files
   std::vector<std::string> entries;
   readLogFiles(&entries);

   // rejoin the lines and return
   std::string logFile = boost::algorithm::join(entries, "\n\n");
   pResponse->setContentType("text/plain");
   pResponse->setCacheableBody(logFile, request);
}


class LogDataSource : public utils::TableDataSource<std::string>
{
public:
   LogDataSource()
      : utils::TableDataSource<std::string>(
           "log",
           "Log Messages (most recent entries first)",
           100,
           columns())
   {
   }

private:
   bool includeRow(const std::string& row, const std::string& term) const
   {
      return boost::algorithm::icontains(row, term);
   }

   json::Object rowAsJson(const std::string& row) const
   {
      json::Object entryJson;
      LogEntry entry = parseLogEntry(row);
      if (!entry.empty())
         entryJson["0"] = htmlForEntry(entry);
      return entryJson;
   }

   static std::vector<utils::TableColumn> columns()
   {
      // single un-named column
      std::vector<utils::TableColumn> cols;
      cols.push_back(utils::TableColumn());
      return cols;
   }
};

Error renderLogs(const core::http::Request&, std::ostream& ostr)
{
   // render template
   std::map<std::string,std::string> vars;
   vars["datatable"] = LogDataSource().tableHTML();
   return utils::renderTemplate("pages/logs.html", vars, ostr);
}

void logDataSourceHandler(const http::Request& request,
                          http::Response* pResponse)
{
   // read the log files
   std::vector<std::string> entries;
   readLogFiles(&entries);

   // forward request to log data source
   LogDataSource().handleRequest(request, entries, pResponse);
}

} // anonymous namespace

Error initialize()
{
   // page handler for logs admin page
   admin::addPageHandler("logs", boost::bind(renderLogs, _1, _2));

   // handler for log data source
   admin::addBlockingHandler("log-data-source",
                             boost::bind(logDataSourceHandler, _1, _2));

   // handler for view full log
   admin::addBlockingHandler("view-full-log", viewFullLogHandler);

   return Success();
}

} // namespace logs
} // namespace pages
} // namespace admin
