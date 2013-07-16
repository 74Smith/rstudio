/*
 * LogsPage.hpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#ifndef ADMIN_LOGS_LOGS_PAGE
#define ADMIN_LOGS_LOGS_PAGE

namespace core {
   class Error;
}

namespace admin {
namespace logs {

core::Error initializeLogsPage();

} // namespace logs
} // namespace admin

#endif // ADMIN_LOGS_LOGS_PAGE

