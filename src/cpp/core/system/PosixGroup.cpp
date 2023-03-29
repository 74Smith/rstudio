/*
 * PosixGroup.cpp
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

#include <core/system/PosixGroup.hpp>

#include <pwd.h>
#include <grp.h>
#include <unistd.h>

#include <chrono>
#include <iostream>

#include <boost/lexical_cast.hpp>

#include <shared_core/Error.hpp>
#include <core/Log.hpp>
#include <core/Exec.hpp>
#include <shared_core/SafeConvert.hpp>
#include <core/system/System.hpp>
#include <core/system/User.hpp>
#include <core/Thread.hpp>

namespace rstudio {
namespace core {
namespace system {
namespace group {

namespace {

const int kNotFoundError = EACCES;

struct GroupCache {
   Group group;
   std::chrono::steady_clock::time_point cacheTime;
};

std::map<std::string, GroupCache> s_groupNameCache;
std::map<gid_t, GroupCache> s_groupIdCache;

// Stores the list of group ids for a given user
struct UserGroupCache {
   std::vector<GidType> groupIds;
   std::chrono::steady_clock::time_point cacheTime;
};

std::map<std::string, UserGroupCache> s_userGroupCache;

boost::mutex s_groupCacheMutex;

// TODO: change this to 5 minutes after testing!
std::chrono::duration<double> s_groupCacheDuration = std::chrono::milliseconds(5000);

template <typename T>
Error groupFrom(const boost::function<int(
                 T, struct group*, char*, size_t, struct group**)>& getGroup,
                T value,
                Group* pGroup)
{
   struct group grp;
   struct group* temp;
   int buffSize = ::sysconf(_SC_GETGR_R_SIZE_MAX); // ask for buffer size
   if (buffSize == -1)
      buffSize = 4096; // some systems return -1, be conservative!

   // keep attempting to read until we pass a buffer of sufficient size
   std::vector<char> buffer;
   int result = 0;
   do
   {
      buffer.resize(buffSize);

      // attempt the read
      result = getGroup(value, &grp, buffer.data(), buffer.size(), &temp);

      // if we fail, double the buffer prior to retry
      if (result == ERANGE)
         buffSize *= 2;

   } while (result == ERANGE);

   if (temp == nullptr)
   {
      if (result == 0) // will happen if group is not found
         result = kNotFoundError;
      Error error = systemError(result, ERROR_LOCATION);
      error.addProperty("group-value", safe_convert::numberToString(value));
      return error;
   }
   else
   {
      pGroup->groupId = grp.gr_gid;
      pGroup->name = grp.gr_name;

      // populate vector of users
      char** pUsers = grp.gr_mem;
      while (*pUsers)
      {
         pGroup->members.push_back(*(pUsers++));
      }
   }
   return Success();
}

void addGroupToCache(const Group& group)
{
   GroupCache cacheEnt;
   cacheEnt.group = group;
   cacheEnt.cacheTime = std::chrono::steady_clock::now();
   LOCK_MUTEX(s_groupCacheMutex)
   {
      s_groupNameCache[group.name] = cacheEnt;
      s_groupIdCache[group.groupId] = cacheEnt;
   }
   END_LOCK_MUTEX
}

Error updateGroupCacheByName(const std::string& name, Group* pGroup, const std::string& opName)
{
   Error error = groupFrom<const char *>(::getgrnam_r, name.c_str(), pGroup);

   if (!error)
   {
      addGroupToCache(*pGroup);

      //LOG_DEBUG_MESSAGE(opName + " to group cache with name: " + name + ":" + std::to_string(pGroup->groupId) +
      //                  " to cache (size: " + std::to_string(s_groupNameCache.size()) + ") from name lookup");

      return Success();
   }
   else
   {
      LOG_DEBUG_MESSAGE("Error from groupFromName during: '" + opName + "' group: " + name + ": " + error.asString());

      return error;
   }
}

Error updateGroupCacheById(gid_t gid, Group* pGroup, const std::string& opName)
{
   Error error = groupFrom<gid_t>(::getgrgid_r, gid, pGroup);

   if (!error)
   {
      addGroupToCache(*pGroup);

      //LOG_DEBUG_MESSAGE(opName + " to group cache with: " + pGroup->name + ":" + std::to_string(gid) +
      //                  " to cache (size: " + std::to_string(s_groupNameCache.size()) + ") from id lookup");

      return Success();
   }
   else
   {
      LOG_DEBUG_MESSAGE("Error from groupFromId during: '" + opName + "' group id: " + std::to_string(gid) + ": " + error.asString());

      return error;
   }
}

std::vector<GidType> updateUserGroupCache(const User& user, const std::string& opName)
{
   // define a different gid type if we are on Mac vs Linux
   // BSD expects int values, but Linux expects unsigned ints
#ifndef __APPLE__
   typedef gid_t GIDTYPE;
#else
   typedef int GIDTYPE;
#endif

   const std::string& username = user.getUsername();

   LOG_DEBUG_MESSAGE(opName + " group list for user: " + username);

   // get the groups for the user - we start with 100 groups which should be enough for most cases
   // if it is not, resize the vector with the correct amount of groups and try again
   int numGroups = 100;
   std::vector<GIDTYPE> gids(numGroups);
   while (getgrouplist(username.c_str(), user.getGroupId(), gids.data(), &numGroups) == -1)
   {
      gids.resize(numGroups);
   }

   std::vector<GidType> groupIds;
   groupIds.reserve(numGroups);
   for(int i = 0; i < numGroups; i++) {
      groupIds.push_back(static_cast<GidType>(gids[i]));
   }


   UserGroupCache cacheEnt;
   cacheEnt.groupIds = groupIds;
   cacheEnt.cacheTime = std::chrono::steady_clock::now();
   LOCK_MUTEX(s_groupCacheMutex)
   {
      s_userGroupCache[username] = cacheEnt;
   }
   END_LOCK_MUTEX

   LOG_DEBUG_MESSAGE("Finished group list for user: " + user.getUsername() + " with: " + std::to_string(groupIds.size()) + " groups");
   
   return groupIds;
}

} // anonymous namespace

Error groupFromName(const std::string& name, Group* pGroup)
{
   auto it = s_groupNameCache.find(name);
   if (it == s_groupNameCache.end())
   {
      return updateGroupCacheByName(name, pGroup, "Adding by name");
   }
   else
   {
      std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();

      if (it->second.cacheTime + s_groupCacheDuration > now)
      {
         *pGroup = it->second.group;

         return Success();
      }
      else
      {
         return updateGroupCacheByName(name, pGroup, "Updating by name");
      }
   }
}

Error groupFromId(gid_t gid, Group* pGroup)
{
   auto it = s_groupIdCache.find(gid);
   if (it == s_groupIdCache.end())
   {
      return updateGroupCacheById(gid, pGroup, "Adding by id");
   }
   else
   {
      std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();

      if (it->second.cacheTime + s_groupCacheDuration > now)
      {
         *pGroup = it->second.group;
         return Success();
      }
      else
      {
         return updateGroupCacheById(gid, pGroup, "Updating by id");
      }
   }
}

/**
 * @brief Get all user group Ids
 * @param user user to get groups for
 * @return vector containing the groupIds related to user
 */
std::vector<GidType> userGroupIds(const User& user)
{
   const std::string& username = user.getUsername();

   auto it = s_userGroupCache.find(username);
   if (it == s_userGroupCache.end())
   {
      return updateUserGroupCache(user, "Adding");
   }
   else
   {
      std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();

      if (it->second.cacheTime + s_groupCacheDuration > now)
      {
         return it->second.groupIds;
      }
      else
      {
         return updateUserGroupCache(user, "Updating");
      }
   }
}

Error userGroups(const std::string& userName, std::vector<Group>* pGroups)
{
   User user;
   Error error = getUserFromUsername(userName, user);
   if (error)
   {
      return error;
   }
   auto groupIds = userGroupIds(user);

   // create group objects for each returned group
   for (const auto& groupId : groupIds)
   {
      Group group;
      Error error = groupFromId(groupId, &group);
      if (error)
      {
         return error;
      }

      // move the group into the vector
      // (less expensive than regular copy as we do not have to copy the entire group member vector)
      pGroups->emplace_back(std::move(group));
   }

   return Success();
}

} // namespace group
} // namespace system
} // namespace core
} // namespace rstudio

