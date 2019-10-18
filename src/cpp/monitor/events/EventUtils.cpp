/*
 * EventUtils.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */


#include <monitor/events/EventUtils.hpp>

#include <shared_core/Error.hpp>
#include <core/DateTime.hpp>

#include <core/json/JsonRpc.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace monitor {

json::Object eventToJson(const Event& e)
{
   json::Object eventJson;
   eventJson["scope"] = e.scope();
   eventJson["id"] = e.id();
   eventJson["data"] = e.data();
   eventJson["username"] = e.username();
   eventJson["pid"] = e.pid();
   eventJson["ts"] = date_time::secondsSinceEpoch(e.timestamp());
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
                   date_time::timeFromSecondsSinceEpoch(timestamp));

   return Success();
}


} // namespace monitor
} // namespace rstudio



