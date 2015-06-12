/*
 * FilebaseEvents.cpp
 *
 * Copyright (C) 2009-15 by RStudio, Inc.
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

#include <string>

#include "FilebaseEvents.hpp"

namespace rstudio {
namespace filebase {

EventType eventType(const std::string& type)
{
   if (type == "value")
      return Value;
   else if (type == "child_added")
      return ChildAdded;
   else if (type == "child_changed")
      return ChildChanged;
   else if (type == "child_removed")
      return ChildRemoved;
   else
      return EventTypeMax;
}

std::string eventTypeString(EventType type)
{
   if (type == Value)
      return "value";
   else if (type == ChildAdded)
      return "child_added";
   else if (type == ChildChanged)
      return "child_changed";
   else if (type == ChildRemoved)
      return "child_removed";
   return "";
}

} // namespace filebase
} // namespace rstudio
