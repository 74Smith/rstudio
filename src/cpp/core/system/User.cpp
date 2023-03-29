/*
 * User.cpp
 * 
 * Copyright (C) 2022 by Posit Software, PBC
 *
 * Unless you have received this program directly from Posit Software pursuant to the terms of a commercial license agreement
 * with Posit, then this program is licensed to you under the following terms:
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated
 * documentation files (the "Software"), to deal in the Software without restriction, including without limitation the
 * rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to
 * permit persons to whom the Software is furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all copies or substantial portions of the
 * Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE
 * WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR
 * COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR
 * OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
 *
 */

#include <shared_core/system/User.hpp>

#include <pwd.h>

#include <boost/algorithm/string.hpp>

#include <chrono>

#include <shared_core/Error.hpp>
#include <shared_core/FilePath.hpp>
#include <shared_core/SafeConvert.hpp>
#include <shared_core/system/PosixSystem.hpp>

#include <core/Thread.hpp>
#include <core/Log.hpp>

namespace rstudio {
namespace core {
namespace system {

namespace {

struct UserCache {
   User user;
   std::chrono::steady_clock::time_point cacheTime;
};

std::map<std::string, UserCache> s_usernameCache;
std::map<UidType, UserCache> s_userIdCache;

boost::mutex s_userCacheMutex;

// TODO: change this to 5 minutes after testing!
std::chrono::duration<double> s_userCacheDuration = std::chrono::milliseconds(5000);

void addUserToCache(User& user)
{
   UserCache cacheEnt;
   cacheEnt.user = user;
   cacheEnt.cacheTime = std::chrono::steady_clock::now();
   LOCK_MUTEX(s_userCacheMutex)
   {
      s_usernameCache[user.getUsername()] = cacheEnt;
      s_userIdCache[user.getUserId()] = cacheEnt;
   }
   END_LOCK_MUTEX
}

Error updateUserCacheByUsername(const std::string& in_username, User& out_user, const std::string& opNameForLog)
{
   Error error = User::getUserFromIdentifier(in_username, out_user);
   if (!error)
   {
      addUserToCache(out_user);
      //LOG_DEBUG_MESSAGE(opNameForLog + " user to cache for user: " + in_username + ":" + std::to_string(out_user.getUserId()) +
      //                  " (size: " + std::to_string(s_usernameCache.size()) + ") by name");

      return Success();
   }
   else
   {
      LOG_DEBUG_MESSAGE("Error from getUserFromIdentifier during: '" + opNameForLog + "' user: " + in_username + ": " + error.asString());
      return error;
   }
}

Error updateUserCacheByUserId(const UidType& in_userId, User& out_user, const std::string& opNameForLog)
{
   Error error = User::getUserFromIdentifier(in_userId, out_user);
   if (!error)
   {
      addUserToCache(out_user);
      LOG_DEBUG_MESSAGE("Added user: " + out_user.getUsername() + ":" + std::to_string(in_userId) +
                        " to cache (size: " + std::to_string(s_usernameCache.size()) + ") from id lookup");

       return Success();
   }
   else
   {
      LOG_DEBUG_MESSAGE("Error from getUserFromIdentifier for: " + std::to_string(in_userId) + ": " + error.asString());
      return error;
   }
}

} // anon namespace 

Error getUserFromUsername(const std::string& in_username, User& out_user)
{
   auto it = s_usernameCache.find(in_username);
   if (it == s_usernameCache.end())
   {
      return updateUserCacheByUsername(in_username, out_user, "Adding");
   }
   else 
   {
      std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();

      if (it->second.cacheTime + s_userCacheDuration > now) 
      {
         out_user = it->second.user;
      }
      else
      {
         return updateUserCacheByUsername(in_username, out_user, "Updating");
      }
   }

   return Success();
}

Error getUserFromUserId(UidType in_userId, User& out_user)
{
   auto it = s_userIdCache.find(in_userId);
   if (it == s_userIdCache.end())
   {
      return updateUserCacheByUserId(in_userId, out_user, "Adding");
   }
   else 
   {
      std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();

      if (it->second.cacheTime + s_userCacheDuration > now) 
      {
         out_user = it->second.user;
      }
      else
      {
         return updateUserCacheByUserId(in_userId, out_user, "Updating");
      }
   }

   return Success();
}

void removeUserFromCache(const std::string& in_username)
{
   // TODO: mutex for add and remove just so these stay in sync
   auto it = s_usernameCache.find(in_username);
   if (it != s_usernameCache.end())
   {
      LOCK_MUTEX(s_userCacheMutex)
      {
          UidType uid = it->second.user.getUserId();
          s_usernameCache.erase(in_username);
          s_userIdCache.erase(uid);
      }
      END_LOCK_MUTEX

      LOG_DEBUG_MESSAGE("Removed user: " + in_username + " from cache - (now: " + std::to_string(s_usernameCache.size()) + ")");
      if (s_userIdCache.size() != s_usernameCache.size())
         LOG_WARNING_MESSAGE("Warning user cache sizes do not match: " + std::to_string(s_usernameCache.size()) + " != " + std::to_string(s_userIdCache.size()));
   }
}

} // namespace system
} // namespace core
} // namespace rstudio

