/*
 * EventDatabase.cpp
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


#include <monitor/events/EventDatabase.hpp>

#include <boost/format.hpp>
#include <boost/regex.hpp>

#include <core/Error.hpp>
#include <core/DateTime.hpp>
#include <core/SafeConvert.hpp>
#include <core/FileSerializer.hpp>

using namespace core;

namespace monitor {

EventDatabase::EventDatabase(const FilePath& eventsDir)
   : eventDBFile_(eventsDir.childPath("events_v1")),
     rotatedEventDBFile_(eventsDir.childPath("events_v1_rotated")),
     recordRegex_("^(\\d+):(\\d+):([^:]+):(\\d+):(\\d+):(.*)?$")
{
}

void EventDatabase::insert(const Event& event)
{
   rotateEventDB();

   Error error = appendToFile(eventDBFile_, eventToRecord(event));
   if (error)
      LOG_ERROR(error);
}

void EventDatabase::query(EventQuery query)
{
   // make sure the files are loaded
   ensureLoaded();

   // reverse scan
   for (int i=(lines_.size()-1); i >=0 ; i--)
   {
      // ensure event
      if (events_[i].empty())
         events_[i] = eventFromRecord(lines_[i]);

      // execute query and terminate if it returns false
      if (!query(events_[i]))
         break;
   }
}

void EventDatabase::reload()
{
   lines_.clear();
   events_.clear();
   ensureLoaded();
}

void EventDatabase::rotateEventDB()
{
   // rotate/remove every 1 megabyte
   const size_t kLogMax = 1024*1024;

   if (eventDBFile_.exists() && eventDBFile_.size() > kLogMax)
   {
      // first remove the rotated log file if it exists
      Error error = rotatedEventDBFile_.removeIfExists();
      if (error)
         LOG_ERROR(error);

      // now rotate the log file
      error = eventDBFile_.move(rotatedEventDBFile_);
      if (error)
         LOG_ERROR(error);
   }
}

void EventDatabase::ensureLoaded()
{
   if (lines_.empty())
   {
      // read main event db file
      if (eventDBFile_.exists())
      {
         Error error = readStringVectorFromFile(eventDBFile_,  &lines_);
         if (error)
            LOG_ERROR(error);
      }

      // read and prepend rotated file if it exists
      if (rotatedEventDBFile_.exists())
      {
         std::vector<std::string> lines;
         Error error = readStringVectorFromFile(rotatedEventDBFile_, &lines);
         if (error)
            LOG_ERROR(error);
         lines_.insert(lines_.begin(), lines.begin(), lines.end());
      }

      // resize the events to match the lines
      events_.clear();
      events_.resize(lines_.size());
   }
}

std::string EventDatabase::eventToRecord(const Event& event)
{
   // fixed format for seconds
   std::ostringstream secsOstr;
   int ts = date_time::secondsSinceEpoch(event.timestamp());
   secsOstr << std::fixed << ts;

   boost::format fmt("%1%:%2%:%3%:%4%:%5%:%6%\n");
   return boost::str(fmt %
                     event.scope() %
                     event.id() %
                     event.username() %
                     event.pid() %
                     secsOstr.str() %
                     event.data());
}

Event EventDatabase::eventFromRecord(const std::string& record)
{
   boost::smatch match;
   if (boost::regex_match(record, match, recordRegex_))
   {
      using namespace safe_convert;
      int scope = stringTo<int>(match[1], 0);
      int id = stringTo<int>(match[2], 0);
      PidType pid = stringTo<PidType>(match[4], 0);
      double ts = stringTo<double>(match[5], 0);

      return Event((EventScope)scope,
                   id,
                   match[6],
                   match[3],
                   pid,
                   date_time::timeFromSecondsSinceEpoch(ts));
   }
   else
   {
      return Event();
   }
}

} // namespace monitor



