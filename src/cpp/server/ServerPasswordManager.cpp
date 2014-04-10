/*
 * ServerPasswordManager.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#include <server/ServerPasswordManager.hpp>

#include <core/system/PosixSystem.hpp>

using namespace core;

namespace server {

PasswordManager& passwordManager()
{
   static PasswordManager instance;
   return instance;
}

PasswordManager::PasswordManager()
{
}

core::Error PasswordManager::initialize()
{
   LOCK_MUTEX(mutex_)
   {
      return dictionary_.allocate();
   }
   END_LOCK_MUTEX

   return Success();
}

void PasswordManager::setCached(const std::string& username,
                                const std::string& password)
{
   LOCK_MUTEX(mutex_)
   {
      // attempt to add to the cache
      Error error = dictionary_.set(username, password);

      // if the cache was full then try clearing it and adding again
      if (error)
      {
         if (error.code() == boost::system::errc::not_enough_memory)
         {
            // remove all existing entries
            dictionary_.removeAll();

            // attempt to set again -- if this fails it's entirely unexpected
            // and it's basically fatal (as passwords will no longer be able
            // to flow from login into the PAM sessions code)
            Error error = dictionary_.set(username, password);
            if (error)
               LOG_ERROR(error);
         }
         else
         {
            // also basically fatal
            LOG_ERROR(error);
         }
      }
   }
   END_LOCK_MUTEX
}

const char* PasswordManager::getCached(const std::string& username)
{
   LOCK_MUTEX(mutex_)
   {
      return dictionary_.get(username);
   }
   END_LOCK_MUTEX

   return NULL;
}

void PasswordManager::removeCached(const std::string& username)
{
   LOCK_MUTEX(mutex_)
   {
      dictionary_.remove(username);
   }
   END_LOCK_MUTEX
}

} // namespace server

