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

#include <core/Error.hpp>
#include <core/DateTime.hpp>
#include <core/FileSerializer.hpp>

using namespace core;

namespace monitor {

namespace {

std::string eventToRecord(const Event& event)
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

Event eventFromRecord(const std::string& record)
{
   return Event();
}


} // anonymous namespace

EventDatabase::EventDatabase(const FilePath& eventsDir)
   : eventsDir_(eventsDir)
{
}

FilePath EventDatabase::eventDBPath() const
{
   return eventsDir_.childPath("events_v1");
}

void EventDatabase::insert(const Event& event)
{
   Error error = appendToFile(eventDBPath(), eventToRecord(event));
   if (error)
      LOG_ERROR(error);
}



} // namespace monitor



