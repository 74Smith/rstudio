/*
 * EventUtils.hpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#ifndef MONITOR_EVENT_UTILS_HPP
#define MONITOR_EVENT_UTILS_HPP

#include <shared_core/json/Json.hpp>

#include <monitor/events/Event.hpp>

namespace rstudio {
namespace core {
   class Error;
}
}

namespace rstudio {
namespace monitor {

core::json::Object eventToJson(const Event& event);

core::Error eventFromJson(const core::json::Object& eventJson,
                          Event* pEvent);

} // namespace monitor
} // namespace rstudio

#endif // MONITOR_EVENT_UTILS_HPP

