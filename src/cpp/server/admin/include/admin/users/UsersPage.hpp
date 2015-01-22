/*
 * UsersPage.hpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#ifndef ADMIN_USERS_USERS_PAGE
#define ADMIN_USERS_USERS_PAGE

namespace rstudio {
namespace core {
   class Error;
}
}

namespace rstudio {
namespace admin {
namespace users {

core::Error initializeUsersPage();

} // namespace users
} // namespace admin
} // namespace rstudio

#endif // ADMIN_USERS_USERS_PAGE

