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
