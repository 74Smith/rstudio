/*
 * EventUtils.cpp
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


#include <monitor/events/EventUtils.hpp>

#include <core/Error.hpp>
#include <core/DateTime.hpp>

#include <core/json/JsonRpc.hpp>

using namespace core;

namespace monitor {

json::Object eventToJson(const Event& e)
{
   json::Object eventJson;
   eventJson["scope"] = e.scope();
   eventJson["id"] = e.id();
   eventJson["data"] = e.data();
   eventJson["username"] = e.username();
   eventJson["pid"] = e.pid();
   eventJson["ts"] = date_time::millisecondsSinceEpoch(e.timestamp());
   return eventJson;
}

Error eventFromJson(const json::Object& eventJson,
                    Event* pEvent)
{
   int scope, id;
   std::string data, username;
   PidType pid;
   double timestamp;
   Error error = json::readObject(eventJson,
                                  "scope", &scope,
                                  "id", &id,
                                  "data", &data,
                                  "username", &username,
                                  "pid", &pid,
                                  "ts", &timestamp);
   if (error)
      return error;

   *pEvent = Event(static_cast<EventScope>(scope),
                   id,
                   data,
                   username,
                   pid,
                   date_time::timeFromMillisecondsSinceEpoch(timestamp));

   return Success();
}


} // namespace monitor



