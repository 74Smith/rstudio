/*
 * ServerWorkspaces.hpp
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

#ifndef SERVER_CORE_SESSION_EVENTS_HPP
#define SERVER_CORE_SESSION_EVENTS_HPP

#include <string>

#include <shared_core/Error.hpp>
#include <core/json/JsonRpc.hpp>

#include <core/system/System.hpp>

namespace rstudio {
namespace server_core {
namespace sessions {

/*
 * Used for reporting local/non job launcher session status.
 *   - originates in rserver-launcher, sent as a distributed event to rserver
 *   - rserver will broadcast to the cluster and route to any local rworkspaces
 */
struct SessionStatusEvent
{
   SessionStatusEvent() {}

   SessionStatusEvent(const std::string& username, const std::string& sessionId,
                      const std::string& status, const PidType pid,
                      const int exitCode) :
      username(username), sessionId(sessionId),
      status(status), pid(pid),
      exitCode(exitCode) {}

   static core::Error fromJson(const core::json::Object& json,
                               SessionStatusEvent* pOut);

   core::json::Object toJson() const;

   std::string username;
   std::string sessionId;
   std::string status;
   PidType pid;
   int exitCode;

   struct Status
   {
      static constexpr const char* Starting = "Starting";
      static constexpr const char* Finished = "Finished";
   };
};

} // namespace sessions
} // namespace server_core
} // namespace rstudio

#endif
