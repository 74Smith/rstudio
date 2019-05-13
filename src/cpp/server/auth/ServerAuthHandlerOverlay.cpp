/*
 * ServerAuthHandlerOverlay.cpp
 *
 * Copyright (C) 2019 by RStudio, Inc.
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


#include <server/auth/ServerAuthHandler.hpp>

#include "../load_balancer/LoadBalancer.hpp"
#include "../ServerDistributedEvents.hpp"

#include <server_core/DistributedEvents.hpp>
#include <server_core/http/SecureCookie.hpp>
#include <core/json/JsonRpc.hpp>
#include <core/system/Crypto.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace auth {
namespace handler {

using namespace rstudio::server_core;

void onCookieRevoked(const std::string& cookie)
{
   // encrypt cookie using secure cookie key
   std::string iv;
   std::string encryptedCookie;
   core::system::crypto::encryptDataAsBase64EncodedString(cookie,
                                                          core::http::secure_cookie::getKey(),
                                                          &iv,
                                                          &encryptedCookie);

   // create and send revoked cookie distributed event
   json::Object data;
   data["iv"] = iv;
   data["payload"] = encryptedCookie;
   DistributedEvent event(DistEvtRevokedCookie, data, "server");

   Error error = server_core::distributed_events::emitDistributedEvent(kDistEvtTargetServer,
                                                                       kDistEvtTargetServer,
                                                                       event);
   if (error)
      LOG_ERROR(error);
}

namespace overlay {

void handleDistributedEvent(const DistributedEvent& event)
{
   const json::Object& data = event.data();

   if (event.type() == DistEvtRevokedCookie)
   {
      // decrypt cookie and store it in the cache
      std::string iv, payload;
      Error error = json::readObject(data,
                                     "iv", &iv,
                                     "payload", &payload);

      if (error)
      {
         LOG_ERROR(error);
         return;
      }

      std::string cookie;
      error = core::system::crypto::decryptBase64EncodedString(
               payload, core::http::secure_cookie::getKey(), iv, &cookie);

      if (error)
      {
         LOG_ERROR(error);
         return;
      }

      insertRevokedCookie(RevokedCookie(cookie));
   }
}

core::Error initialize()
{
   // handle revoked cookie distributed events coming from other rserver processes
   if (load_balancer::isLoadBalanced())
   {
      distributed_events::addServerDistributedEventHandler(handleDistributedEvent);
   }

   return Success();
}

} // namespace overlay

} // namespace handler
} // namespace auth
} // namespace server
} // namespace rstudio



