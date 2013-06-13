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

#include <core/Error.hpp>
#include <core/FileSerializer.hpp>
#include <core/system/System.hpp>
#include <core/StringUtils.hpp>

#include <admin/AdminRouter.hpp>
#include <admin/AdminUtils.hpp>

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

Error parseLog(const FilePath& logFilePath, std::vector<LogEntry>* pEntries)
{
   // read lines of log file
   std::vector<std::string> lines;
   Error error = core::readStringVectorFromFile(logFilePath, &lines);
   if (error)
      return error;

   // reverse to show most recent first
   std::reverse(lines.begin(), lines.end());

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
         entry.location = string_utils::htmlEscape(match[2]);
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
   pResponse->setCacheableFile(logFilePath(), request);
   pResponse->setContentType("text/plain");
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
