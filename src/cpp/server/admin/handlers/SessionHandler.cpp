/*
 * SessionHandler.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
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

#include "SessionHandler.hpp"

#include <core/Error.hpp>
#include <core/http/Request.hpp>
#include <core/http/Response.hpp>

#include <admin/AdminRouter.hpp>
#include <admin/AdminUtils.hpp>
#include <admin/AdminOptions.hpp>

#include <admin/utils/ProcessUtils.hpp>

using namespace core;

namespace admin {
namespace handlers {
namespace session {

namespace {

void handleSessionRequest(const http::Request& request,
                          http::Response* pResponse)
{
   std::vector<pid_t> processList;
   utils::getProcessList(&processList);
}

} // namespace anonymous

Error initialize()
{
   // REST endpoints
   admin::addBlockingHandler("sessions", handleSessionRequest);

   return Success();
}

} // namespace session
} // namespace handlers
} // namespace admin
