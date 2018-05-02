/*
 * User.cpp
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

#include <cstring>
#include <memory>

#ifndef __APPLE__
#include <libuser/user.h>
#include <libuser/entity.h>
#endif

#include <server_core/system/User.hpp>

namespace rstudio {
namespace server_core {
namespace system {
namespace user {

using namespace core;

#ifndef __APPLE__
namespace {

// ignore deprecation warnings here - we must use GValueArray
// to interface with libuser, even though it is deprecated
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"

typedef std::unique_ptr<GValueArray, decltype(&g_value_array_free)> GValueArrayPtr;
typedef std::unique_ptr<lu_context_t, decltype(&lu_end)> LuContextPtr;
typedef std::unique_ptr<lu_ent_t, decltype(&lu_ent_free)> LuEntPtr;

GValueArrayPtr createGValueArrayId(id_t value)
{
   GValueArray* array = g_value_array_new(1);
   if (!array)
      return GValueArrayPtr(nullptr, g_value_array_free);

   GValue gVal;
   memset(&gVal, 0, sizeof(gVal));

   lu_value_init_set_id(&gVal, value);

   g_value_array_append(array, &gVal);

   GValueArrayPtr pArray(array, g_value_array_free);
   return pArray;
}

Error deleteUserImpl(lu_context_t* context,
                     lu_ent_t* userEntry)
{
   lu_error_t* error = nullptr;

   if (!lu_user_delete(context, userEntry, &error))
   {
      // could not delete existing user
      std::string errorStr = lu_strerror(error);
      int errorCode = error->code;

      lu_error_free(&error);
      return systemError(errorCode, errorStr, ERROR_LOCATION);
   }

   return Success();
}

Error deleteGroupImpl(lu_context_t* context,
                      lu_ent_t* groupEntry)
{
   lu_error_t* error = nullptr;

   if (!lu_group_delete(context, groupEntry, &error))
   {
      // could not delete existing group
      std::string errorStr = lu_strerror(error);
      int errorCode = error->code;

      lu_error_free(&error);
      return systemError(errorCode, errorStr, ERROR_LOCATION);
   }

   return Success();
}

Error initializeContext(lu_context_t** pOutContext)
{
   lu_error_t* error = nullptr;
   *pOutContext = lu_start(nullptr, (lu_entity_type)0, nullptr, nullptr,
                                    lu_prompt_console_quiet, nullptr, &error);

   if (!*pOutContext)
   {
      // could not create context
      std::string errorStr = lu_strerror(error);
      int errorCode = error->code;

      lu_error_free(&error);
      return systemError(errorCode, errorStr, ERROR_LOCATION);
   }

   return Success();
}

} // anonymous namespace

Error deleteUser(const std::string& username)
{
   lu_error_t* luError = nullptr;

   lu_context_t* context;
   Error error = initializeContext(&context);
   if (error)
      return error;
   LuContextPtr pContext(context, lu_end);

   // check to see if user exists
   // if so, delete the existing user before recreating
   lu_ent_t* existingUserEntry = lu_ent_new();
   LuEntPtr pExistingUserEntry(existingUserEntry, lu_ent_free);

   if (lu_user_lookup_name(context, username.c_str(), existingUserEntry, &luError))
   {
      return deleteUserImpl(context, existingUserEntry);
   }

   // user does not exist - successful
   return Success();
}

Error deleteUser(uint32_t uid)
{
   lu_error_t* luError = nullptr;

   lu_context_t* context;
   Error error = initializeContext(&context);
   if (error)
      return error;
   LuContextPtr pContext(context, lu_end);

   // check to see if user exists
   // if so, delete the existing user before recreating
   lu_ent_t* existingUserEntry = lu_ent_new();
   LuEntPtr pExistingUserEntry(existingUserEntry, lu_ent_free);

   if (lu_user_lookup_id(context, uid, existingUserEntry, &luError))
   {
      return deleteUserImpl(context, existingUserEntry);
   }

   // user does not exist - successful
   return Success();
}

Error deleteGroup(const std::string& groupName)
{
   lu_error_t* luError = nullptr;

   lu_context_t* context;
   Error error = initializeContext(&context);
   if (error)
      return error;
   LuContextPtr pContext(context, lu_end);

   // check to see if we need to create the group
   lu_ent_t* groupEntry = lu_ent_new();
   LuEntPtr pGroupEntry(groupEntry, lu_ent_free);
   if (!pGroupEntry)
      return systemError(boost::system::errc::not_enough_memory, ERROR_LOCATION);

   if (lu_group_lookup_name(context, groupName.c_str(), groupEntry, &luError))
   {
      return deleteGroupImpl(context, groupEntry);
   }

   // group does not exist - delete success
   return Success();
}

Error deleteGroup(uint32_t gid)
{
   lu_error_t* luError = nullptr;

   lu_context_t* context;
   Error error = initializeContext(&context);
   if (error)
      return error;
   LuContextPtr pContext(context, lu_end);

   // check to see if we need to create the group
   lu_ent_t* groupEntry = lu_ent_new();
   LuEntPtr pGroupEntry(groupEntry, lu_ent_free);
   if (!pGroupEntry)
      return systemError(boost::system::errc::not_enough_memory, ERROR_LOCATION);

   if (lu_group_lookup_id(context, (gid_t)gid, groupEntry, &luError))
   {
      return deleteGroupImpl(context, groupEntry);
   }

   // group does not exist - delete success
   return Success();
}

Error createUser(const std::string& username,
                 uint32_t uid,
                 uint32_t gid,
                 bool overrideExisting)
{
   // initialize gtype - this must be called when running older versions of the library
   // in newer versions, it is called automatically, but some of our supported platforms
   // run the older library where it must be invoked by the user
   g_type_init();

   lu_error_t* luError = nullptr;

   GValueArrayPtr gUids = createGValueArrayId(uid);
   GValueArrayPtr gGids = createGValueArrayId(gid);

   if (!gUids || !gGids)
      return systemError(boost::system::errc::not_enough_memory, ERROR_LOCATION);

   // initialize libuser
   lu_context_t* context;
   Error error = initializeContext(&context);
   if (error)
      return error;
   LuContextPtr pContext(context, lu_end);

   if (overrideExisting)
   {
      error = deleteGroup(gid);
      if (error)
         return error;
   }

   // create group
   lu_ent_t* groupEntry = lu_ent_new();
   LuEntPtr pGroupEntry(groupEntry, lu_ent_free);
   if (!pGroupEntry)
      return systemError(boost::system::errc::not_enough_memory, ERROR_LOCATION);

   lu_group_default(context, username.c_str(), false, groupEntry);
   lu_ent_set(groupEntry, LU_GIDNUMBER, gGids.get());

   if (!lu_group_add(context, groupEntry, &luError))
   {
      // could not create group
      std::string errorStr = lu_strerror(luError);
      int errorCode = luError->code;

      lu_error_free(&luError);

      return systemError(errorCode, errorStr, ERROR_LOCATION);
   }

   if (overrideExisting)
   {
      error = deleteUser(uid);
      if (error)
         return error;
   }

   // create user
   lu_ent_t* userEntry = lu_ent_new();
   LuEntPtr pUserEntry(userEntry, lu_ent_free);
   if (!pUserEntry)
      return systemError(boost::system::errc::not_enough_memory, ERROR_LOCATION);

   lu_user_default(context, username.c_str(), false, userEntry);
   lu_ent_set(userEntry, LU_UIDNUMBER, gUids.get());
   lu_ent_set(userEntry, LU_GIDNUMBER, gGids.get());
   if (!lu_user_add(context, userEntry, &luError))
   {
      // could not create user
      std::string errorStr = lu_strerror(luError);
      int errorCode = luError->code;

      lu_error_free(&luError);

      return systemError(errorCode, errorStr, ERROR_LOCATION);
   }

   return Success();
}

#pragma GCC diagnostic pop
#endif //!__APPLE__

} // namespace user
} // namespace system
} // namespace server_core
} // namespace rstudio
