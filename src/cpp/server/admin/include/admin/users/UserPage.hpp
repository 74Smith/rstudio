/*
 * UserPage.hpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#ifndef ADMIN_USERS_USER_PAGE
#define ADMIN_USERS_USER_PAGE

namespace rstudio {
namespace core {
   class Error;
}
}

namespace rstudio {
namespace admin {
namespace users {

core::Error initializeUserPage();

} // namespace users
} // namespace admin
} // namespace rstudio

#endif // ADMIN_USERS_USER_PAGE

