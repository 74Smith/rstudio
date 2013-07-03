/*
 * EventUtils.hpp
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

