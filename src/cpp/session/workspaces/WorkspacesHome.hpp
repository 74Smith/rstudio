/*
 * WorkspacesHome.hpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#ifndef SESSION_WORKSPACES_HOME_HPP
#define SESSION_WORKSPACES_HOME_HPP

#include <string>

namespace rstudio {

namespace core {
namespace http {
   class Request;
   class Response;
}
}

namespace session {
namespace workspaces {
namespace home {

void apiRequestHandler(const core::http::Request& request,
                       core::http::Response* pResponse);

} // namespace home
} // namespace workspaces
} // namespace session
} // namespace rstudio

#endif // SESSION_WORKSPACES_HOME_HPP

