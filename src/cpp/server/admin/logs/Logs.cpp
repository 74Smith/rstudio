/*
 * Logs.cpp
 *
 * Copyright (C) 2022 by RStudio, PBC
 *
 */

#include <admin/logs/Logs.hpp>

#include <iostream>
#include <vector>

#include <boost/regex.hpp>
#include <boost/format.hpp>
#include <boost/foreach.hpp>
#include <boost/make_shared.hpp>
#include <boost/algorithm/string/split.hpp>
#include <boost/algorithm/string/join.hpp>
#include <boost/algorithm/string/predicate.hpp>

#include <core/DateTime.hpp>
#include <shared_core/Error.hpp>
#include <core/FileSerializer.hpp>
#include <core/system/System.hpp>
#include <core/StringUtils.hpp>
#include <shared_core/json/Json.hpp>

#include <monitor/MonitorConstants.hpp>

#include <admin/AdminRouter.hpp>
#include <admin/AdminUtils.hpp>
#include <admin/AdminOptions.hpp>
#include <admin/AdminDataTable.hpp>

using namespace rstudio::core;
using namespace boost::placeholders;

namespace rstudio {
namespace admin {
namespace logs {

namespace {

const char * const kUserQueryParam = "user";

FilePath currentLogFilePath()
{
   return options().logPath().completeChildPath(kMonitorLogFileStem ".log");
}

FilePath rotatedLogFilePath()
{
   return options().logPath().completeChildPath(kMonitorLogFileStem ".rotated.log");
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
          boost::algorithm::starts_with(loc, "activation/") ||
          boost::algorithm::starts_with(loc, "server/admin") ||
          boost::algorithm::starts_with(loc, "server/google_auth") ||
          boost::algorithm::starts_with(loc, "server/launcher") ||
          boost::algorithm::starts_with(loc, "server/metrics") ||
          boost::algorithm::starts_with(loc, "server/monitor") ||
          boost::algorithm::starts_with(loc, "server/nginx") ||
          boost::algorithm::starts_with(loc, "server/ServerActivation") ||
          boost::algorithm::starts_with(loc, "server/ServerAdmin") ||
          boost::algorithm::starts_with(loc, "server/ServerLauncher") ||
          boost::algorithm::starts_with(loc, "server/ServerAdmin") ||
          boost::algorithm::starts_with(loc, "server/ServerHealthCheck") ||
          boost::algorithm::starts_with(loc, "server/ServerLicense") ||
          boost::algorithm::starts_with(loc, "server/ServerMainOverlay") ||
          boost::algorithm::starts_with(loc, "server/ServerMonitor") ||
          boost::algorithm::starts_with(loc, "server/ServerNginx") ||
          boost::algorithm::starts_with(loc, "server/ServerProxyAuth") ||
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
   // timestamp and program
   using namespace boost::algorithm;

   LogEntry entry;

   boost::regex fullRe("^(.*?)\\[([^\\]]+)\\]([^;]+);(.*)");
   boost::regex crashRe("^(.*?)\\[([^\\]]+)\\]([^;]+)");
   boost::smatch match;
   if (boost::regex_match(line, match, fullRe))
   {
      entry.timestamp = match[1];
      trim(entry.timestamp);
      entry.program = match[2];
      trim(entry.program);
      entry.message = match[3];
      trim(entry.message);
      entry.location = match[4];
      trim(entry.location);
   }
   else if (boost::regex_match(line, match, crashRe))
   {
      entry.timestamp = match[1];
      trim(entry.timestamp);
      entry.program = match[2];
      trim(entry.program);
      entry.message = match[3];
      trim(entry.message);
      entry.location = "";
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

bool doesNotContain(const std::string& input, const std::string& term)
{
   return !boost::algorithm::contains(input, term);
}

void adjustTimeStrings(std::vector<std::string>& entries)
{
   boost::posix_time::time_duration tzOffset = date_time::getUtcOffset();

   BOOST_FOREACH(std::string& entry, entries)
   {
      size_t index = entry.find('[');
      if (index == std::string::npos)
         continue;
      index = index - 1;

      std::string dateTimeStr = entry.substr(0, index);
      dateTimeStr += " +00:00"; // set the time zone to UTC
      std::string restOfStr = entry.substr(index + 1);

      // change the date time string from UTC to server time zone
      boost::posix_time::ptime ptime;
      date_time::parseUtcTimeFromFormatString(dateTimeStr, "%d %b %Y %H:%M:%S %ZP", &ptime);
      ptime = ptime + tzOffset;
      dateTimeStr = date_time::format(ptime, "%d %b %Y %H:%M:%S");

      entry = dateTimeStr + " " + restOfStr;
   }
}

void logDataSourceHandler(const http::Request& request,
                          http::Response* pResponse)
{
   // read the log files
   std::vector<std::string> entries;
   readLogFiles(&entries);

   // perform username filter if a user query param is specified
   std::string username = request.queryParamValue(kUserQueryParam);
   if (!username.empty())
   {
      std::string term = "rsession-" + username;
      entries.erase(std::remove_if(entries.begin(),
                                   entries.end(),
                                   boost::bind(doesNotContain, _1, term)),
                    entries.end());
   }

   // adjust time to be in server time zone if specified
   bool useServerTimeZone = options().monitorLogUseServerTimeZone();
   if (useServerTimeZone)
   {
      // modify the entry strings to contain
      // the adjusted time information (in server's time zone)
      adjustTimeStrings(entries);
   }

   // forward request to log data source
   LogsDataTable().handleRequest(request, entries, pResponse);
}

} // anonymous namespace




LogsDataTable::LogsDataTable(const std::string& username, bool includeHeader)
   : DataTable<std::string>(
        "logs",
        "Log Messages (most recent entries first)",
        100,
        false, // no border
        false, // not condensed
        columns(),
        SortSpec(),
        includeHeader,
        -1), //  no auto-refresh
     username_(username)
{
}

bool LogsDataTable::includeRow(const std::string& row, const std::string& term) const
{
   return boost::algorithm::icontains(row, term);
}

json::Object LogsDataTable::rowAsJson(const std::string& row) const
{
   json::Object entryJson;
   LogEntry entry = parseLogEntry(row);
   if (!entry.empty())
      entryJson["0"] = string_utils::filterControlChars(htmlForEntry(entry));
   return entryJson;
}

std::string LogsDataTable::dataSourceQueryString() const
{
   if (!username_.empty())
   {
      boost::format fmt("?%1%=%2%");
      return boost::str(fmt % kUserQueryParam
                            % http::util::urlEncode(username_));
   }
   else
   {
      return std::string();
   }
}

std::vector<LogsDataTable::Column> LogsDataTable::columns()
{
   // single un-named column
   std::vector<Column> cols;
   cols.push_back(Column());
   return cols;
}


Error initialize()
{
   // handler for log data source
   admin::addBlockingHandler("logs-data-source",
                             boost::bind(logDataSourceHandler, _1, _2));

   return Success();
}

} // namespace logs
} // namespace admin
} // namespace rstudio
