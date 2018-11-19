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

#include <server_core/DistributedEvents.hpp>
#include <core/http/AsyncConnection.hpp>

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

void modelRequestHandler(
         boost::shared_ptr<core::http::AsyncConnection> pConnection);

void newSessionRequestHandler(
         const core::http::Request& request, core::http::Response* pResponse);

void newSessionUrlRequestHandler(
         const core::http::Request& request, core::http::Response* pResponse);

void deleteSessionDirRequestHandler(
         const core::http::Request& request, core::http::Response* pResponse);

void shutdownSessionsRequestHandler(
         boost::shared_ptr<core::http::AsyncConnection> pConnection);

void killSessionsRequestHandler(
         boost::shared_ptr<core::http::AsyncConnection> pConnection);

void suspendSessionsRequestHandler(
         boost::shared_ptr<core::http::AsyncConnection> pConnection);

void handleEvent(const server_core::DistributedEvent& event,
                 boost::shared_ptr<core::http::AsyncConnection> pConnection);

void initialize();

} // namespace home
} // namespace workspaces
} // namespace session
} // namespace rstudio

#endif // SESSION_WORKSPACES_HOME_HPP

