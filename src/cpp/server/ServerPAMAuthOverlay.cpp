/*
 * ServerPAMAuthOverlay.cpp
 *
 * Copyright (C) 2022 by Posit Software, PBC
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

#include "ServerPAMAuth.hpp"

#include "load_balancer/LoadBalancer.hpp"
#include "ServerDistributedEvents.hpp"

#include <core/DistributedEvents.hpp>
#include <server_core/http/SecureCookie.hpp>
#include <core/json/JsonRpc.hpp>
#include <core/system/Crypto.hpp>

#include <server/ServerOptionsOverlay.hpp>
#include <server/ServerPasswordManager.hpp>

#include <shared_core/Error.hpp>

namespace rstudio {
namespace server {
namespace pam_auth {

namespace overlay {

using namespace rstudio::core;

bool s_loadBalancedPamPasswordForwarding = false;

bool canSetSignInCookies()
{
   return !passwordManager().isActive();
}

void onUserPasswordAvailable(const std::string& username,
                             const std::string& password)
{
   if (passwordManager().isActive())
   {
      LOG_DEBUG_MESSAGE("Storing password for " + username);
      passwordManager().set(username, password);
   }
   if (s_loadBalancedPamPasswordForwarding)
   {
      // encrypt user's password using secure cookie key
      std::string iv;
      std::string encryptedPassword;
      core::system::crypto::encryptAndBase64Encode(password,
                                                   core::http::secure_cookie::getKey(),
                                                   iv,
                                                   encryptedPassword);

      // create and send password update distributed event
      json::Object data;
      data["username"] = username;
      data["iv"] = iv;
      data["payload"] = encryptedPassword;
      DistributedEvent event(DistEvtPamPasswordUpdated, data, "server");

      Error error = core::distributed_events::emitDistributedEvent(kDistEvtTargetServer,
                                                                          kDistEvtTargetServer,
                                                                          event);
      if (error)
         LOG_ERROR(error);

      LOG_DEBUG_MESSAGE("Event: sent store for " + username);
   }
   else
   {
      LOG_DEBUG_MESSAGE("No Event: store for " + username);
   }
}

void onUserPasswordUnavailable(const std::string& username,
                               bool signedOut)
{
   if (passwordManager().isActive())
   {
      LOG_DEBUG_MESSAGE("Removing password for " + username);
      passwordManager().remove(username);
   }
   if (signedOut && s_loadBalancedPamPasswordForwarding)
   {
      // create and send password removed distributed event
      json::Object data;
      data["username"] = username;
      DistributedEvent event(DistEvtPamPasswordRemoved, data, "server");

      Error error = core::distributed_events::emitDistributedEvent(kDistEvtTargetServer,
                                                                          kDistEvtTargetServer,
                                                                          event);
      if (error)
         LOG_ERROR(error);

      LOG_DEBUG_MESSAGE("Event: sent removal for " + username);
   }
   else
   {
      LOG_DEBUG_MESSAGE("No Event: removal for " + username);
   }
}

void handleDistributedEvent(const DistributedEvent& event)
{
   const json::Object& data = event.data();

   if (event.type() == DistEvtPamPasswordUpdated)
   {
      // decrypt password and store it in the cache
      std::string username, iv, payload;
      Error error = json::readObject(data,
                                     "username", username,
                                     "iv", iv,
                                     "payload", payload);

      if (error)
      {
         LOG_ERROR(error);
         return;
      }

      std::string password;
      error = core::system::crypto::decryptAndBase64Decode(
               payload, core::http::secure_cookie::getKey(), iv, password);

      if (error)
      {
         LOG_ERROR(error);
         return;
      }

      LOG_DEBUG_MESSAGE("Event: Storing password for " + username);
      passwordManager().set(username, password);
   }
   else if (event.type() == DistEvtPamPasswordRemoved)
   {
      // remove user's password from the cache
      std::string username;
      Error error = json::readObject(data,
                                     "username", username);

      if (error)
      {
         LOG_ERROR(error);
         return;
      }

      LOG_DEBUG_MESSAGE("Event: Removing password for " + username);
      passwordManager().remove(username);
   }
}

core::Error initialize()
{
   // handle pam password update distributed event coming from other rserver processes
   if (getServerBoolOption(kAuthPamSessionsUsePassword) && load_balancer::isLoadBalanced())
   {
      s_loadBalancedPamPasswordForwarding = true;
      distributed_events::addServerDistributedEventHandler(handleDistributedEvent);
      LOG_DEBUG_MESSAGE("Password events enabled");
   }
   else
   {
      LOG_DEBUG_MESSAGE("Password events disabled");
   }

   return Success();
}

} // namespace overlay
} // namespace pam_auth
} // namespace server
} // namespace rstudio
