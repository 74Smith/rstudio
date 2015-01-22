/*
 * SessionsPage.hpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#ifndef ADMIN_SESSIONS_SESSIONS_PAGE
#define ADMIN_SESSIONS_SESSIONS_PAGE

namespace rstudio {
namespace core {
   class Error;
}
}

namespace rstudio {
namespace admin {
namespace sessions {

core::Error initializeSessionsPage();

} // namespace sessions
} // namespace admin
} // namespace rstudio


#endif // ADMIN_SESSIONS_SESSIONS_PAGE

