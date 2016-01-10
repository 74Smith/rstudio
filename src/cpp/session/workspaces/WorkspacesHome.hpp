/*
 * WorkspacesHome.hpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#ifndef SESSION_WORKSPACES_HOME_HPP
#define SESSION_WORKSPACES_HOME_HPP

#include <string>

#include <boost/shared_ptr.hpp>

#include <core/http/AsyncConnection.hpp>

namespace rstudio {
namespace session {
namespace workspaces {
namespace home {

void apiRequestHandler(boost::shared_ptr<core::http::AsyncConnection> pConn);

void initialize();

} // namespace home
} // namespace workspaces
} // namespace session
} // namespace rstudio

#endif // SESSION_WORKSPACES_HOME_HPP

