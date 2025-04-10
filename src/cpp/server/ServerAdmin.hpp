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
} // namespace rstudio

namespace rstudio {
namespace server {
namespace admin {

struct AdminUser
{
   std::string username;
   bool isSuperuser;
};

/**
 * @brief Handles the HTTP request when administrative features are disabled.
 *
 * This function processes HTTP requests to admin endpoints when administrative
 * features have been disabled for the server. It displays the server error page
 * that directs the user on how to enable admin tools
 *
 * @param username The username of the requesting user
 * @param request The HTTP request that triggered this handler
 * @param pResponse Pointer to the HTTP response object to be populated
 */
void handleAdminDisabled(const std::string& username,
                         const core::http::Request& request,
                         core::http::Response* pResponse);

/**
 * @brief Displays an error page to the user.
 *
 * This function is responsible for rendering an error page based on the
 * provided error details and HTTP request/response objects.
 *
 * @param userIdentifier A unique identifier for the user encountering the
 * error.
 * @param errorDescription A brief description of the error type or category.
 * @param errorMessage A detailed message explaining the error.
 * @param statusCode The HTTP status code to be sent in the response.
 * @param request The HTTP request object associated with the error.
 * @param response The HTTP response object to be populated with the error page.
 */
void showErrorPage(const std::string& userIdentifier,
                   const std::string& errorDescription,
                   const std::string& errorMessage,
                   int statusCode,
                   const core::http::Request& request,
                   core::http::Response& response);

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
boost::optional<AdminUser>
validateAdminRequest(const std::string& userIdentifier);

/**
 * @brief Sets the proxy headers for an admin user.
 *
 * This function configures the necessary proxy headers for an admin user
 * identified by the given admin user. It uses the provided asynchronous
 * HTTP client to set these headers.
 *
 * @param adminUser The admin user for which to set the headers.
 * @param ptrClient A shared pointer to an asynchronous HTTP client used to set
 * the headers.
 */
void setAdminUserProxyHeaders(
    const AdminUser& adminUser,
    boost::shared_ptr<core::http::IAsyncClient> ptrClient);

core::Error initialize();

} // namespace admin
} // namespace server
} // namespace rstudio

#endif // SERVER_ADMIN_HPP
