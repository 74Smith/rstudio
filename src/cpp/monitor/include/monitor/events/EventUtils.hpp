/*
 * EventUtils.hpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#ifndef MONITOR_EVENT_UTILS_HPP
#define MONITOR_EVENT_UTILS_HPP

#include <core/json/Json.hpp>

#include <monitor/events/Event.hpp>

namespace core {
   class Error;
}

namespace monitor {

core::json::Object eventToJson(const Event& event);

core::Error eventFromJson(const core::json::Object& eventJson,
                          Event* pEvent);

} // namespace monitor

#endif // MONITOR_EVENT_UTILS_HPP

