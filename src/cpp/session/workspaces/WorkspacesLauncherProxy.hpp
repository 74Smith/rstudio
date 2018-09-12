/*
 * WorkspacesLauncherProxy.hpp
 *
 * Copyright (C) 2018 by RStudio, Inc.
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

#ifndef SESSION_WORKSPACES_LAUNCHER_PROXY_HPP
#define SESSION_WORKSPACES_LAUNCHER_PROXY_HPP

#include <boost/shared_ptr.hpp>
#include <core/http/AsyncConnection.hpp>

namespace rstudio {
namespace session {
namespace workspaces {

void proxyLauncherRequest(boost::shared_ptr<core::http::AsyncConnection> ptrConnection);

} // namespace workspaces
} // namespace session
} // namespace rstudio

#endif
