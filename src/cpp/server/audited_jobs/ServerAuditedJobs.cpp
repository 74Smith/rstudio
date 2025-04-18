/*
 * ServerAuditedJobs.cpp
 *
 * Copyright (C) 2025 by Posit Software, PBC
 *
 * Unless you have received this program directly from Posit Software pursuant
 * to the terms of a commercial license agreement with Posit Software, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

#include "ServerAuditedJobs.hpp"

#include "AuditDetailsStore.hpp"
#include "AuditedJobsRpc.hpp"

#include <server/ServerOptionsOverlay.hpp>

#include <server_core/ServerDatabase.hpp>
#include <server/session/ServerSessionRpc.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace audited_jobs {

IAuditedJobStore& auditedJobStore()
{
static const auto getConnection = []()
{ return server_core::database::getConnection(); };
static AuditedJobStore store(getConnection);
return store;
}

core::Error initialize()
{
   if (!getServerBoolOption(kAuditedJobs))
   {
      LOG_DEBUG_MESSAGE("Audited jobs is not enabled");
      return Success();
   }

   // initialize storage for audited jobs output
   Error error = initializeStore();
   if (error)
   {
      return error;
   }

   auto handleGetCompletedJobs = 
      [](const std::string& username,
         boost::shared_ptr<core::http::AsyncConnection> pConnection)
   {
      return getCompletedAuditedJobsHandler(username, pConnection, auditedJobStore());
   };

   session_rpc::addHttpProxyHandler("/get_completed_audited_jobs", handleGetCompletedJobs);

   return Success();
}

} // namespace audited_jobs
} // namespace server
} // namespace rstudio
