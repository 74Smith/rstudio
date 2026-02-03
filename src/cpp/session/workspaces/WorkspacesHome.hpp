/*
 * WorkspacesHome.hpp
 *
 * Copyright (C) 2022 by RStudio, PBC
 *
 * Unless you have received this program directly from RStudio pursuant
 * to the terms of a commercial license agreement with RStudio, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

#ifndef SESSION_WORKSPACES_HOME_HPP
#define SESSION_WORKSPACES_HOME_HPP

#include <string>

#include <boost/shared_ptr.hpp>

#include <core/DistributedEvents.hpp>
#include <core/http/AsyncConnection.hpp>

#include <core/r_util/RActiveSessions.hpp>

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

void setSessionLabelRequestHandler(
         const core::http::Request& request, core::http::Response* pResponse);

void deleteSessionDirRequestHandler(
         const core::http::Request& request, core::http::Response* pResponse);

void writeNotebookPathHandler(
         const core::http::Request& request, core::http::Response* pResponse);

void shutdownSessionsRequestHandler(
         boost::shared_ptr<core::http::AsyncConnection> pConnection);

void killSessionsRequestHandler(
         boost::shared_ptr<core::http::AsyncConnection> pConnection);

void suspendSessionsRequestHandler(
         boost::shared_ptr<core::http::AsyncConnection> pConnection);

void updateSessionLaunchParamsHandler(
         const core::http::Request& request, core::http::Response* pResponse);

void downloadSessionRequestHandler(const core::http::Request& request,
                                   core::http::Response* pResponse);

void getSessionTimeoutsHandler(const core::http::Request& request,
                               core::http::Response* pResponse);

void closeProjectHandler(
         boost::shared_ptr<core::http::AsyncConnection> pConnection);

void handleEvent(const core::DistributedEvent& event,
                 boost::shared_ptr<core::http::AsyncConnection> pConnection);

void initialize();

std::shared_ptr<core::r_util::IActiveSessionsStorage> activeSessionsStorage();

} // namespace home
} // namespace workspaces
} // namespace session
} // namespace rstudio

#endif // SESSION_WORKSPACES_HOME_HPP

