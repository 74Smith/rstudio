/*
 * EventDatabase.hpp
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

#ifndef MONITOR_EVENT_DATABASE_HPP
#define MONITOR_EVENT_DATABASE_HPP

#include <boost/utility.hpp>

#include <core/FilePath.hpp>

#include <monitor/events/Event.hpp>

namespace monitor {

class EventDatabase : boost::noncopyable
{
public:
   explicit EventDatabase(const core::FilePath& eventsDir);

   void insert(const Event& event);

private:
   void rotateEventDB();

private:
   core::FilePath eventDBFile_;
   core::FilePath rotatedEventDBFile_;
};

} // namespace monitor

#endif // MONITOR_EVENT_DATABASE_HPP

