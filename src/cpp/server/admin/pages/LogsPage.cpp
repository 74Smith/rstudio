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
#include <core/Algorithm.hpp>
#include <core/FileSerializer.hpp>
#include <core/SafeConvert.hpp>
#include <core/system/System.hpp>
#include <core/StringUtils.hpp>
#include <core/json/Json.hpp>

#include <monitor/MonitorConstants.hpp>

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
   std::string timestamp;
   std::string program;
   std::string message;
   std::string location;
};

FilePath logFilePath()
{
   return options().logPath().childPath(kMonitorLogFileStem ".log");
}

FilePath rotatedLogFilePath()
{
   return options().logPath().childPath(kMonitorLogFileStem ".rotated.log");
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

std::string locationAsHtml(const LogEntry& logEntry)
{
   if (boost::algorithm::starts_with(logEntry.message, "CLIENT EXCEPTION"))
      return gwtLocationAsHtml(logEntry.location);
   else
      return cppLocationAsHtml(logEntry.location);
}

Error readLog(const FilePath& logFilePath, std::vector<std::string>* pLines)
{
   // read lines of log file
   if (logFilePath.exists())
   {
      Error error = core::readStringVectorFromFile(logFilePath, pLines);
      if (error)
         return error;
   }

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
   boost::regex re("^(.*?)\\[([^\\]]+)\\]([^;]+);(.*)");
   BOOST_FOREACH(const std::string& line, lines)
   {
      boost::smatch match;
      if (boost::regex_match(line, match, re))
      {
         // timestamp and program
         using namespace boost::algorithm;
         LogEntry entry;
         entry.timestamp = match[1];
         trim(entry.timestamp);
         entry.program = match[2];
         trim(entry.program);
         entry.message = match[3];
         trim(entry.message);
         entry.location = match[4];
         trim(entry.location);

         // add entry
         pEntries->push_back(entry);
      }
   }


   return Success();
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

class LogEntryManager : boost::noncopyable
{
public:
   explicit LogEntryManager(const FilePath& logDir)
      : logDir_(logDir), maxViewableEntries_(0)
   {
   }

   // get access tot he entries
   std::vector<LogEntry>& logEntries()
   {
      return logEntries_;
   }

   // reset by re-reading the log files and setting the max viewable entries
   void reset()
   {
      loadEntries(false);
      maxViewableEntries_ = logEntries_.size();
   }

   // ensure the entries are loaded (they can get unloaded by a purge)
   void ensureLoaded()
   {
      if (logEntries_.empty())
      {
         // load the entries (truncate if necessary)
         loadEntries(true);
      }
   }

   // purge the entries
   // (return bool so we can bind this as a PeriodicCommand)
   bool purge()
   {
      logEntries_.clear();
      return true;
   }

private:
   void loadEntries(bool truncate)
   {
      // clear existing
      logEntries_.clear();

      // parse the logs
      parseLogIfExists(rotatedLogFilePath());
      parseLogIfExists(logFilePath());

      // truncate if requested
      if (truncate)
      {
         if (logEntries_.size() > maxViewableEntries_)
            logEntries_.resize(maxViewableEntries_);
      }

      // reverse to show most recent first
      std::reverse(logEntries_.begin(), logEntries_.end());
   }

   void parseLogIfExists(const FilePath& targetPath)
   {
      if (targetPath.exists())
      {
         Error error = parseLog(targetPath, &logEntries_);
         if (error)
            LOG_ERROR(error);
      }
   }

private:
   FilePath logDir_;
   size_t maxViewableEntries_;
   std::vector<LogEntry> logEntries_;
};


Error renderLogs(std::ostream& ostr,
                 boost::shared_ptr<LogEntryManager> pLogEntryManager)
{  
   // reset the log entry manager
   pLogEntryManager->reset();

   // render template
   std::map<std::string,std::string> vars;
   std::string logCaption = "Log Messages (most recent entries first)";
   vars["caption"] = logCaption;
   return utils::renderTemplate("pages/logs.html", vars, ostr);
}

void viewFullLogHandler(const http::Request& request,
                        http::Response* pResponse)
{
   // read lines of rotated log file
   std::vector<std::string> allLines;
   Error error = readLog(rotatedLogFilePath(), &allLines);
   if (error)
   {
      pResponse->setError(http::status::NotFound, error.summary());
      return;
   }

   // read lines of log file
   std::vector<std::string> lines;
   error = readLog(logFilePath(), &lines);
   if (error)
   {
      pResponse->setError(http::status::NotFound, error.summary());
      return;
   }

   // combine the vectors together then reverse them
   allLines.insert(allLines.end(), lines.begin(), lines.end());
   std::reverse(allLines.begin(), allLines.end());

   // rejoin them
   std::string logFile = boost::algorithm::join(allLines, "\n\n");

   pResponse->setContentType("text/plain");
   pResponse->setCacheableBody(logFile, request);
}

bool entryMatches(const LogEntry& entry, const std::string& term)
{
   return boost::algorithm::icontains(entry.message, term) ||
          boost::algorithm::icontains(entry.location, term);
}

void logDataSourceHandler(const http::Request& request,
                          http::Response* pResponse,
                          boost::shared_ptr<LogEntryManager> pLogEntryManager)
{
   // ensure we have log entries (they are periodically purged from memory)
   pLogEntryManager->ensureLoaded();

   // read parameters
   int sEcho = request.queryParamValue<int>("sEcho", 0);
   size_t iDisplayStart = request.queryParamValue<size_t>("iDisplayStart", 0);
   size_t iDisplayLength = request.queryParamValue<size_t>("iDisplayLength", 0);
   std::string sSearch = request.queryParamValue("sSearch");

   // filter the entries on search term if need be
   std::vector<LogEntry>* pTargetEntries = &(pLogEntryManager->logEntries());
   std::vector<LogEntry> filteredEntries;
   if (!sSearch.empty())
   {
      core::algorithm::copy_if(pLogEntryManager->logEntries().begin(),
                               pLogEntryManager->logEntries().end(),
                               std::back_inserter(filteredEntries),
                               boost::bind(entryMatches, _1, sSearch));
      pTargetEntries = &filteredEntries;
   }


   // cap boundaries
   iDisplayStart = std::min(iDisplayStart, pTargetEntries->size()-1);
   iDisplayLength = std::min(iDisplayLength,
                             pTargetEntries->size()-iDisplayStart);

   // build data to return
   json::Object dataJson;
   double records = safe_convert::numberTo<double>(pTargetEntries->size(), 0);
   dataJson["iTotalRecords"] = records;
   dataJson["iTotalDisplayRecords"] = records;
   dataJson["sEcho"] = sEcho;
   json::Array rowsJson;
   for (size_t i=iDisplayStart; i<(iDisplayStart+iDisplayLength); i++)
   {
      const LogEntry& entry = pTargetEntries->at(i);
      json::Object rowJson;
      rowJson["0"] = htmlForEntry(entry);
      rowsJson.push_back(rowJson);

   }
   dataJson["aaData"] = rowsJson;
   std::stringstream str;
   json::write(dataJson, str);

   // set response
   pResponse->setNoCacheHeaders();
   pResponse->setContentType("application/json");
   pResponse->setBody(str);
}

} // anonymous namespace

Error initialize()
{
   // create log entry manager
   boost::shared_ptr<LogEntryManager> pLogEntryManager
         = boost::make_shared<LogEntryManager>(admin::options().logPath());

   // purge log entries periodically to reclaim memory
   admin::schedulePeriodicWork(
               boost::posix_time::minutes(5),
               boost::bind(&LogEntryManager::purge, pLogEntryManager));

   // page handler for logs admin page
   admin::addPageHandler(
                 "logs",
                 boost::bind(renderLogs, _1, pLogEntryManager));

   // handler for log data source
   admin::addBlockingHandler(
                 "log-data-source",
                 boost::bind(logDataSourceHandler, _1, _2, pLogEntryManager));

   // handler for view full log
   admin::addBlockingHandler(
                 "view-full-log",
                 viewFullLogHandler);

   return Success();
}

} // namespace logs
} // namespace pages
} // namespace admin
