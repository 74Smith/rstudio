/*
 * AuditUtils.hpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#ifndef MONITOR_AUDIT_UTILS_HPP
#define MONITOR_AUDIT_UTILS_HPP

#include <core/json/Json.hpp>

#include <monitor/audit/Command.hpp>

namespace rstudio {
namespace core {
   class Error;
}
}

namespace rstudio {
namespace monitor {
namespace audit {


core::json::Object commandToJson(const Command& command);

core::Error commandFromJson(const core::json::Object& commandJson,
                            Command* pCommand);


} // namespace audit
} // namespace monitor
} // namespace rstudio

#endif // MONITOR_AUDIT_UTILS_HPP

