/*
 * User.cpp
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

#include <server_core/system/User.hpp>

#include <core/system/LibraryLoader.hpp>

#include <cstring>
#include <memory>

#ifndef __APPLE__
#include <libuser/user.h>
#include <libuser/entity.h>
#endif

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
typedef std::unique_ptr<struct lu_ent, decltype(&lu_ent_free)> LuEntPtr;

class LibUser
{
public:
   LibUser() :
      pHandle_(nullptr),
      pContext_(nullptr)
   {
   }

   ~LibUser()
   {
      closeLibrary();
   }

   // library initialization
   Error initialize()
   {
      if (pContext_)
         return Success();

      // load libuser
      Error error = core::system::loadLibrary("libuser.so", &pHandle_);
      if (error)
         return error;

      // load all needed functions
      error = core::system::loadSymbol(pHandle_,
                                       "lu_end",
                                       reinterpret_cast<void**>(&lu_end));
      if (error)
          return error;

      error = core::system::loadSymbol(pHandle_,
                                       "lu_ent_free",
                                       reinterpret_cast<void**>(&lu_ent_free));
      if (error)
          return error;

      error = core::system::loadSymbol(pHandle_,
                                       "lu_ent_new",
                                       reinterpret_cast<void**>(&lu_ent_new));
      if (error)
          return error;

      error = core::system::loadSymbol(pHandle_,
                                       "lu_ent_set",
                                       reinterpret_cast<void**>(&lu_ent_set));
      if (error)
          return error;

      error = core::system::loadSymbol(pHandle_,
                                       "lu_ent_add",
                                       reinterpret_cast<void**>(&lu_ent_add));
      if (error)
          return error;

      error = core::system::loadSymbol(pHandle_,
                                       "lu_ent_set_string",
                                       reinterpret_cast<void**>(&lu_ent_set_string));
      if (error)
         return error;

      error = core::system::loadSymbol(pHandle_,
                                       "lu_error_free",
                                       reinterpret_cast<void**>(&lu_error_free));
      if (error)
          return error;

      error = core::system::loadSymbol(pHandle_,
                                       "lu_group_add",
                                       reinterpret_cast<void**>(&lu_group_add));
      if (error)
          return error;

      error = core::system::loadSymbol(pHandle_,
                                       "lu_group_default",
                                       reinterpret_cast<void**>(&lu_group_default));
      if (error)
          return error;

      error = core::system::loadSymbol(pHandle_,
                                       "lu_group_delete",
                                       reinterpret_cast<void**>(&lu_group_delete));
      if (error)
          return error;

      error = core::system::loadSymbol(pHandle_,
                                       "lu_group_modify",
                                       reinterpret_cast<void**>(&lu_group_modify));
      if (error)
          return error;

      error = core::system::loadSymbol(pHandle_,
                                       "lu_group_lookup_id",
                                       reinterpret_cast<void**>(&lu_group_lookup_id));
      if (error)
          return error;

      error = core::system::loadSymbol(pHandle_,
                                       "lu_group_lookup_name",
                                       reinterpret_cast<void**>(&lu_group_lookup_name));
      if (error)
          return error;

      error = core::system::loadSymbol(pHandle_,
                                       "lu_prompt_console_quiet",
                                       reinterpret_cast<void**>(&lu_prompt_console_quiet));
      if (error)
          return error;

      error = core::system::loadSymbol(pHandle_,
                                       "lu_value_init_set_id",
                                       reinterpret_cast<void**>(&lu_value_init_set_id));
      if (error)
          return error;

      error = core::system::loadSymbol(pHandle_,
                                       "lu_start",
                                       reinterpret_cast<void**>(&lu_start));
      if (error)
          return error;

      error = core::system::loadSymbol(pHandle_,
                                       "lu_strerror",
                                       reinterpret_cast<void**>(&lu_strerror));
      if (error)
          return error;

      error = core::system::loadSymbol(pHandle_,
                                       "lu_user_add",
                                       reinterpret_cast<void**>(&lu_user_add));
      if (error)
          return error;

      error = core::system::loadSymbol(pHandle_,
                                       "lu_user_default",
                                       reinterpret_cast<void**>(&lu_user_default));
      if (error)
          return error;

      error = core::system::loadSymbol(pHandle_,
                                       "lu_user_delete",
                                       reinterpret_cast<void**>(&lu_user_delete));
      if (error)
          return error;

      error = core::system::loadSymbol(pHandle_,
                                       "lu_user_lookup_id",
                                       reinterpret_cast<void**>(&lu_user_lookup_id));
      if (error)
          return error;

      error = core::system::loadSymbol(pHandle_,
                                       "lu_user_lookup_name",
                                       reinterpret_cast<void**>(&lu_user_lookup_name));
      if (error)
          return error;

      // invoke lu_start to initialize the library
      struct lu_error* err = nullptr;
      pContext_ = lu_start(nullptr,
                           (lu_entity_type)0,
                           nullptr,
                           nullptr,
                           lu_prompt_console_quiet,
                           nullptr,
                           &err);

      if (!pContext_)
      {
         // could not create context
         std::string errorStr = lu_strerror(err);
         int errorCode = err->code;

         lu_error_free(&err);
         return systemError(errorCode, errorStr, ERROR_LOCATION);
      }

      return Success();
   }

   void closeLibrary()
   {
      // free libuser context
      if (pContext_)
         lu_end(pContext_);

      // free shared library
      if (pHandle_)
         core::system::closeLibrary(pHandle_);

      pContext_ = nullptr;
      pHandle_ = nullptr;
   }

   // public method interface to the underlying function pointers
   LuEntPtr EntNew() const
   {
      struct lu_ent* ent = lu_ent_new();
      return LuEntPtr(ent, lu_ent_free);
   }

   void EntSet(const LuEntPtr& pEnt,
               const char* attr,
               const GValueArray* values)
   {
      lu_ent_set(pEnt.get(), attr, values);
   }

   void EntAdd(const LuEntPtr& pEnt,
               const char* attr,
               const GValue* value)
   {
      lu_ent_add(pEnt.get(), attr, value);
   }

   void EntSetString(const LuEntPtr& pEnt,
                     const char* attr,
                     const std::string& value)
   {
      lu_ent_set_string(pEnt.get(), attr, value.c_str());
   }

   Error GroupAdd(const LuEntPtr& pEnt)
   {
      struct lu_error* luError = nullptr;

      if (!lu_group_add(pContext_, pEnt.get(), &luError))
      {
         // could not create group
         std::string errorStr = lu_strerror(luError);
         int errorCode = luError->code;

         lu_error_free(&luError);
         return systemError(errorCode, errorStr, ERROR_LOCATION);
      }

      return Success();
   }

   void GroupDefault(const char* name,
                     gboolean systemAccount,
                     const LuEntPtr& pEnt)
   {
      lu_group_default(pContext_, name, systemAccount, pEnt.get());
   }


   Error GroupDelete(const LuEntPtr& pEnt)
   {
      struct lu_error* luError = nullptr;

      if (!lu_group_delete(pContext_, pEnt.get(), &luError))
      {
         // could not delete existing group
         std::string errorStr = lu_strerror(luError);
         int errorCode = luError->code;

         lu_error_free(&luError);
         return systemError(errorCode, errorStr, ERROR_LOCATION);
      }

      return Success();
   }

   Error GroupModify(const LuEntPtr& pEnt)
   {
      struct lu_error* luError = nullptr;

      if (!lu_group_modify(pContext_, pEnt.get(), &luError))
      {
         // could not modify existing group
         std::string errorStr = lu_strerror(luError);
         int errorCode = luError->code;

         lu_error_free(&luError);
         return systemError(errorCode, errorStr, ERROR_LOCATION);
      }

      return Success();
   }

   bool GroupLookupId(gid_t gid,
                      const LuEntPtr& pEnt)
   {
      struct lu_error* luError = nullptr;
      return lu_group_lookup_id(pContext_, gid, pEnt.get(), &luError);
   }

   bool GroupLookupName(const char* name,
                        const LuEntPtr& pEnt)
   {
      struct lu_error* luError = nullptr;
      return lu_group_lookup_name(pContext_, name, pEnt.get(), &luError);
   }

   void ValueInitSetId(GValue* value,
                       id_t id) const
   {
      lu_value_init_set_id(value, id);
   }

   Error UserAdd(const LuEntPtr& pEnt)
   {
      struct lu_error* luError = nullptr;

      if (!lu_user_add(pContext_, pEnt.get(), &luError))
      {
         // could not create user
         std::string errorStr = lu_strerror(luError);
         int errorCode = luError->code;

         lu_error_free(&luError);
         return systemError(errorCode, errorStr, ERROR_LOCATION);
      }

      return Success();
   }

   void UserDefault(const char* name,
                    gboolean systemAccount,
                    const LuEntPtr& pEnt)
   {
      lu_user_default(pContext_, name, systemAccount, pEnt.get());
   }

   Error UserDelete(const LuEntPtr& pEnt)
   {
      struct lu_error* luError = nullptr;

      if (!lu_user_delete(pContext_, pEnt.get(), &luError))
      {
         // could not delete user
         std::string errorStr = lu_strerror(luError);
         int errorCode = luError->code;

         lu_error_free(&luError);
         return systemError(errorCode, errorStr, ERROR_LOCATION);
      }

      return Success();
   }

   bool UserLookupId(uid_t uid,
                     const LuEntPtr& pEnt)
   {
      struct lu_error* luError = nullptr;
      return lu_user_lookup_id(pContext_, uid, pEnt.get(), &luError);
   }

   bool UserLookupName(const char* name,
                       const LuEntPtr& pEnt)
   {
      struct lu_error* luError = nullptr;
      return !lu_user_lookup_name(pContext_, name, pEnt.get(), &luError);
   }

private:
   // libuser function pointers
   void (*lu_end)(struct lu_context* ctx);
   struct lu_ent* (*lu_ent_new)();
   void (*lu_ent_free)(struct lu_ent* ent);
   void (*lu_ent_set)(struct lu_ent* ent,
                      const char* attr,
                      const GValueArray* values);
   void (*lu_ent_add)(struct lu_ent* ent,
                      const char* attr,
                      const GValue* value);
   void (*lu_ent_set_string)(struct lu_ent* ent,
                             const char* attr,
                             const char* value);
   void (*lu_error_free)(struct lu_error** error);
   gboolean (*lu_group_add)(struct lu_context* context,
                            struct lu_ent* ent,
                            struct lu_error** error);
   gboolean (*lu_group_default)(struct lu_context* ctx,
                                const char* name,
                                gboolean system_account,
                                struct lu_ent* ent);
   gboolean (*lu_group_delete)(struct lu_context* context,
                               struct lu_ent* ent,
                               struct lu_error** error);
   gboolean (*lu_group_modify)(struct lu_context* context,
                               struct lu_ent* ent,
                               struct lu_error** error);
   gboolean (*lu_group_lookup_id)(struct lu_context* context,
                                  gid_t gid,
                                  struct lu_ent* ent,
                                  struct lu_error** error);
   gboolean (*lu_group_lookup_name)(struct lu_context* context,
                                    const char* name,
                                    struct lu_ent* ent,
                                    struct lu_error** error);
   gboolean (*lu_prompt_console_quiet)(lu_prompt* prompts,
                                       int count,
                                       gpointer callback_data,
                                       struct lu_error** error);
   void (*lu_value_init_set_id)(GValue* value,
                                id_t id);
   struct lu_context* (*lu_start)(const char* authname,
                                  lu_entity_type auth_type,
                                  const char* modules,
                                  const char* create_modules,
                                  lu_prompt_fn* prompter,
                                  gpointer callback_data,
                                  struct lu_error** error);
   const char* (*lu_strerror)(struct lu_error* error);
   gboolean (*lu_user_add)(struct lu_context* context,
                           struct lu_ent* ent,
                           struct lu_error** error);
   gboolean (*lu_user_default)(struct lu_context* ctx,
                               const char* name,
                               gboolean system_account,
                               struct lu_ent* ent);
   gboolean (*lu_user_delete)(struct lu_context* context,
                              struct lu_ent* ent,
                              struct lu_error** error);
   gboolean (*lu_user_lookup_id)(struct lu_context* context,
                                 uid_t uid,
                                 struct lu_ent* ent,
                                 struct lu_error** error);
   gboolean (*lu_user_lookup_name)(struct lu_context* context,
                                   const char* name,
                                   struct lu_ent* ent,
                                   struct lu_error** error);

   // data members
   void* pHandle_;
   struct lu_context* pContext_;
};

LibUser s_libUser;

GValueArrayPtr createGValueArrayId(const LibUser& lib,
                                   id_t value)
{
   GValueArray* array = g_value_array_new(1);
   if (!array)
      return GValueArrayPtr(nullptr, g_value_array_free);

   GValue gVal;
   memset(&gVal, 0, sizeof(gVal));

   lib.ValueInitSetId(&gVal, value);

   g_value_array_append(array, &gVal);

   GValueArrayPtr pArray(array, g_value_array_free);
   return pArray;
}

Error deleteUser(LibUser& libUser,
                 uint32_t uid)
{
   LuEntPtr pExistingUserEntry = libUser.EntNew();
   if (!pExistingUserEntry)
      return systemError(boost::system::errc::not_enough_memory, ERROR_LOCATION);

   // check to see if user exists
   // if so, delete the existing user before recreating
   if (libUser.UserLookupId(uid, pExistingUserEntry))
      return libUser.UserDelete(pExistingUserEntry);

   // user does not exist - successful
   return Success();
}

Error deleteGroup(LibUser& libUser,
                  uint32_t gid)
{
   LuEntPtr pGroupEntry = libUser.EntNew();
   if (!pGroupEntry)
      return systemError(boost::system::errc::not_enough_memory, ERROR_LOCATION);

   // check to see if we need to create the group
   if (libUser.GroupLookupId(gid, pGroupEntry))
      return libUser.GroupDelete(pGroupEntry);

   // group does not exist - delete success
   return Success();
}

} // anonymous namespace

namespace tests {
Error deleteUser(uint32_t uid) {
   Error error = s_libUser.initialize();
   if (error)
      return error;

   return deleteUser(s_libUser, uid);
}

Error deleteGroup(uint32_t gid) {
   Error error = s_libUser.initialize();
   if (error)
      return error;

   return deleteGroup(s_libUser, gid);
}
}

Error createUser(const std::string& username,
                 uint32_t uid,
                 uint32_t gid,
                 const std::string& homeDir,
                 const std::string& shell,
                 bool overrideExisting)
{
   // initialize gtype - this must be called when running older versions of the library
   // in newer versions, it is called automatically, but some of our supported platforms
   // run the older library where it must be invoked by the user
   g_type_init();

   Error error = s_libUser.initialize();
   if (error)
      return error;

   GValueArrayPtr gUids = createGValueArrayId(s_libUser, uid);
   GValueArrayPtr gGids = createGValueArrayId(s_libUser, gid);

   if (!gUids || !gGids)
      return systemError(boost::system::errc::not_enough_memory, ERROR_LOCATION);

   if (overrideExisting)
   {
      error = deleteGroup(s_libUser, gid);
      if (error)
         return error;
   }

   // create group
   LuEntPtr pGroupEntry = s_libUser.EntNew();
   if (!pGroupEntry)
      return systemError(boost::system::errc::not_enough_memory, ERROR_LOCATION);

   s_libUser.GroupDefault(username.c_str(), false, pGroupEntry);
   s_libUser.EntSet(pGroupEntry, LU_GIDNUMBER, gGids.get());

   error = s_libUser.GroupAdd(pGroupEntry);
   if (error)
      return error;

   if (overrideExisting)
   {
      error = deleteUser(s_libUser, uid);
      if (error)
         return error;
   }

   // create user
   LuEntPtr pUserEntry = s_libUser.EntNew();
   if (!pUserEntry)
      return systemError(boost::system::errc::not_enough_memory, ERROR_LOCATION);

   s_libUser.UserDefault(username.c_str(), false, pUserEntry);
   s_libUser.EntSet(pUserEntry, LU_UIDNUMBER, gUids.get());
   s_libUser.EntSet(pUserEntry, LU_GIDNUMBER, gGids.get());
   s_libUser.EntSetString(pUserEntry, LU_HOMEDIRECTORY, homeDir);
   s_libUser.EntSetString(pUserEntry, LU_LOGINSHELL, shell);

   return s_libUser.UserAdd(pUserEntry);
}

/** Create a unix group with the specified group id */
Error createGroup(const std::string& groupname,
                  const uint32_t gid)
{
   Error error = s_libUser.initialize();
   if (error)
      return error;

   GValueArrayPtr gGids = createGValueArrayId(s_libUser, gid);

   // create group
   LuEntPtr pGroupEntry = s_libUser.EntNew();
   if (!pGroupEntry)
      return systemError(boost::system::errc::not_enough_memory, ERROR_LOCATION);

   s_libUser.GroupDefault(groupname.c_str(), false, pGroupEntry);
   s_libUser.EntSet(pGroupEntry, LU_GIDNUMBER, gGids.get());

   return s_libUser.GroupAdd(pGroupEntry);
}

Error addUserToGroup(const std::string &username,
                     const uint32_t gid)
{
   Error error = s_libUser.initialize();
   if (error)
      return error;

   LuEntPtr pGroupEntry = s_libUser.EntNew();
   if (!pGroupEntry)
      return systemError(boost::system::errc::not_enough_memory, ERROR_LOCATION);

   if (s_libUser.GroupLookupId(gid, pGroupEntry))
   {
      GValue gVal;
      memset(&gVal, 0, sizeof(gVal));
      g_value_init(&gVal, G_TYPE_STRING);

      g_value_set_string(&gVal, username.c_str());
      s_libUser.EntAdd(pGroupEntry, LU_MEMBERNAME, &gVal);

      return s_libUser.GroupModify(pGroupEntry); 
   }
   else
      return systemError(boost::system::errc::invalid_argument, "Group not found: " + std::to_string(gid), ERROR_LOCATION);

}

void closeUserLibrary()
{
   s_libUser.closeLibrary();
}

#pragma GCC diagnostic pop
#endif //!__APPLE__

} // namespace user
} // namespace system
} // namespace server_core
} // namespace rstudio
