/*
 * UsersPage.hpp
 *
 * Copyright (C) 2022 by RStudio, PBC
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

