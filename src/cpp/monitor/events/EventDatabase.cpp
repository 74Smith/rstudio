/*
 * EventDatabase.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */


#include <monitor/events/EventDatabase.hpp>

#include <boost/format.hpp>
#include <boost/regex.hpp>

#include <shared_core/Error.hpp>
#include <core/DateTime.hpp>
#include <shared_core/SafeConvert.hpp>
#include <core/FileSerializer.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace monitor {

EventDatabase::EventDatabase(const FilePath& eventsDir)
   : eventDBFile_(eventsDir.completeChildPath("events_v2")),
     rotatedEventDBFile_(eventsDir.completeChildPath("events_v2_rotated"))
{
}

void EventDatabase::insert(const Event& event)
{
   rotateEventDB();

   Error error = appendStructToFile(eventDBFile_, event);
   if (error)
      LOG_ERROR(error);
}

void EventDatabase::query(EventQuery query)
{
   // make sure the files are loaded
   ensureLoaded();

   // reverse scan
   for (int i=(events_.size()-1); i >=0 ; i--)
   {
      // execute query and terminate if it returns false
      if (!query(events_[i]))
         break;
   }
}

void EventDatabase::reload()
{
   events_.clear();
   ensureLoaded();
}

void EventDatabase::rotateEventDB()
{
   // rotate/remove every 10 megabytes
   const size_t kLogMax = 10*1024*1024;

   if (eventDBFile_.exists() && eventDBFile_.getSize() > kLogMax)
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
   if (events_.empty())
   {
      // read main event db file
      if (eventDBFile_.exists())
      {
         Error error = readStructVectorFromFile<Event>(eventDBFile_,
                                                       &events_);
         if (error)
            LOG_ERROR(error);
      }

      // read and prepend rotated file if it exists
      if (rotatedEventDBFile_.exists())
      {
         std::vector<Event> events;
         Error error = readStructVectorFromFile<Event>(rotatedEventDBFile_,
                                                       &events);
         if (error)
            LOG_ERROR(error);
         events_.insert(events_.begin(), events.begin(), events.end());
      }
   }
}

} // namespace monitor
} // namespace rstudio



