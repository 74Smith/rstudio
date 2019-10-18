/*
 * ServerPasswordManager.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#include <server/ServerPasswordManager.hpp>

#include <core/system/PosixSystem.hpp>

#include <server/ServerOptionsOverlay.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace server {

PasswordManager& passwordManager()
{
   static PasswordManager instance;
   return instance;
}

PasswordManager::PasswordManager()
{
}

bool PasswordManager::isActive() const
{
   return getServerBoolOption(kAuthPamSessionsUsePassword);
}

core::Error PasswordManager::initialize()
{
   // no-op if we aren't active
   if (!isActive())
      return Success();

   // attempt to increase our memlock limit if we are root
   if (core::system::realUserIsRoot())
   {
      RLimitType limit = 128 * 1024;
      Error error = setResourceLimit(core::system::MemlockLimit, 
                                     limit,
                                     limit);
      if (error)
         LOG_ERROR(error);
   }

   // allocate the secure dictionary
   LOCK_MUTEX(mutex_)
   { 
      return dictionary_.allocate();
   }
   END_LOCK_MUTEX
  
   return Success();
}

void PasswordManager::set(const std::string& username,
                          const std::string& password)
{
   // no-op if we aren't active
   if (!isActive())
      return;

   LOCK_MUTEX(mutex_)
   {
      // attempt to add to the cache
      Error error = dictionary_.set(username, password);

      // if the cache was full then try clearing it and adding again
      if (error)
      {
         if (error.getCode() == boost::system::errc::not_enough_memory)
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

const char* PasswordManager::get(const std::string& username)
{
   // no-op if we aren't active
   if (!isActive())
      return NULL;

   LOCK_MUTEX(mutex_)
   {
      return dictionary_.get(username);
   }
   END_LOCK_MUTEX

   return NULL;
}

void PasswordManager::remove(const std::string& username)
{
   // no-op if we aren't active
   if (!isActive())
      return;

   LOCK_MUTEX(mutex_)
   {
      dictionary_.remove(username);
   }
   END_LOCK_MUTEX
}

void PasswordManager::test()
{
   
   for (int i = 0; i<100000; i++)
   {
      std::ostringstream ostr;
      ostr << "value" << i;
      std::string str = ostr.str();
      set(str, str);
   }

   std::cerr << "finished adding" << std::endl;

   int count = 0;
   for (int i = 0; i<100000; i++)
   {
      std::ostringstream ostr;
      ostr << "value" << i;
      std::string str = ostr.str();
      const char * pw = get(str);
      if (pw != NULL)
         count++;
   }

   std::cerr << count << " items currently stored" << std::endl;
}

} // namespace server
} // namespace rstudio

