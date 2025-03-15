/*
 * ServerAdmin.hpp
 * 
 * Created by J.J. Allaire.
 * 
 * Copyright 2009 RStudio Inc. All rights reserved.
 * 
 */


#ifndef SERVER_ADMIN_HPP
#define SERVER_ADMIN_HPP

#include <core/http/AsyncClient.hpp>

#include <boost/optional.hpp>

namespace rstudio {
namespace core {
   class Error;
}
}

namespace rstudio {
namespace server {
namespace admin {

struct AdminUser {
   std::string username;
   bool isSuperuser;
};

/**
 * @brief Validates an admin request based on the user identifier and
 * connection.
 *
 * This function checks if the provided user identifier corresponds to an admin.
 *
 * @param userIdentifier A string representing the unique identifier of the
 * user. Typically determined by the secure HTTP handler wrapper.
 * @param ptrConnection A shared pointer to an asynchronous HTTP connection.
 * @return true if the request is valid and the user is an admin, false
 * otherwise.
 */
boost::optional<AdminUser> validateAdminRequest(
    const std::string& userIdentifier);

/**
 * @brief Sets the proxy headers for an admin user.
 * 
 * This function configures the necessary proxy headers for an admin user
 * identified by the given admin user. It uses the provided asynchronous
 * HTTP client to set these headers.
 * 
 * @param adminUser The admin user for which to set the headers.
 * @param ptrClient A shared pointer to an asynchronous HTTP client used to set the headers.
 */
void setAdminUserProxyHeaders(
    const AdminUser& adminUser,
    boost::shared_ptr<core::http::IAsyncClient> ptrClient);

core::Error initialize();

} // namespace admin
} // namespace server
} // namespace rstudio

#endif // SERVER_ADMIN_HPP

