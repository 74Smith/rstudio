/*
 * EventDatabase.hpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#ifndef MONITOR_EVENT_DATABASE_HPP
#define MONITOR_EVENT_DATABASE_HPP

#include <boost/utility.hpp>
#include <boost/regex.hpp>

#include <shared_core/FilePath.hpp>

#include <monitor/events/Event.hpp>

namespace rstudio {
namespace monitor {

typedef boost::function<bool(const Event&)> EventQuery;

class EventDatabase : boost::noncopyable
{
public:
   explicit EventDatabase(const core::FilePath& eventsDir);

   // insert an event
   void insert(const Event& event);

   // query for events (query returns false when it's done)
   void query(EventQuery query);

   // force a reload of the database
   void reload();

private:
   void rotateEventDB();
   void ensureLoaded();

private:
   core::FilePath eventDBFile_;
   core::FilePath rotatedEventDBFile_;
   std::vector<Event> events_;
};

} // namespace monitor
} // namespace rstudio

#endif // MONITOR_EVENT_DATABASE_HPP

