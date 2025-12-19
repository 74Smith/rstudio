/*
 * PAMSession.hpp
 * 
 * Created by J.J. Allaire.
 * 
 * Copyright 2009-2018 RStudio Inc. All rights reserved.
 * 
 */

#ifndef SERVER_CORE_SYSTEM_PAM_SESSION_HPP
#define SERVER_CORE_SYSTEM_PAM_SESSION_HPP

#include <shared_core/Error.hpp>
#include <core/Log.hpp>

#include <server_core/system/Pam.hpp>

#include <core/system/Environment.hpp>
#include <shared_core/system/SyslogDestination.hpp>

namespace rstudio {
namespace core {
namespace system {

class PAMSession : public PAM
{
public:
   PAMSession(const std::string& service,
              bool silent,
              bool closeOnDestroy = true,
              bool requirePasswordPrompt = true)
      : PAM(service, silent, closeOnDestroy, requirePasswordPrompt)
   {
   }

   virtual int login(const std::string& username, const std::string& password)
   {
      // defualt value for user
      user_ = username;

      // call base
      int status = PAM::login(username, password);
      if (status != PAM_SUCCESS)
         return status;

      // set credentials
      status_ = ::pam_setcred(pamh_, PAM_ESTABLISH_CRED | defaultFlags_);
      if (status_ != PAM_SUCCESS)
      {
         safeLogToSyslog("pam_setcred", log::LogLevel::ERR, "pam_setcred failed: " + lastError());
         return status_;
      }

      // open session
      status_ = ::pam_open_session(pamh_, defaultFlags_);
      if (status_ != PAM_SUCCESS)
      {
         safeLogToSyslog("pam_setcred", log::LogLevel::ERR, "pam_open_session failed: " + lastError());
         return status_;
      }

      // get mapped user name;
      char* pUser = NULL;
      status_ = ::pam_get_item(pamh_, PAM_USER, (const void **)&pUser);
      if (status_ != PAM_SUCCESS)
      {
         safeLogToSyslog("pam_get_item", log::LogLevel::ERR, "pam_get_item failed: " + lastError());
         return status_;
      }
      if (pUser != NULL)
         user_ = std::string(pUser);

      // get environment
      char** pamEnvlist = ::pam_getenvlist(pamh_);
      if (pamEnvlist != NULL)
      {
         for (char** pamEnv = pamEnvlist; *pamEnv != NULL; ++pamEnv)
         {
            core::system::Option envVar;
            if (core::system::parseEnvVar(std::string(*pamEnv), &envVar))
               environment_.push_back(envVar);

            ::free(*pamEnv);
         }
         ::free(pamEnvlist);
      }

      return PAM_SUCCESS;
   }

   const std::string& user() const
   {
      return user_;
   }

   const core::system::Options& environment() const
   {
      return environment_;
   }

   virtual void close()
   {
      // close the session
      status_ = ::pam_close_session(pamh_, defaultFlags_);
      if (status_ != PAM_SUCCESS)
         safeLogToSyslog("pam_close", log::LogLevel::ERR, "pam_close_session failed: " + lastError());

      // delete the credentials
      status_ = ::pam_setcred(pamh_, PAM_DELETE_CRED | defaultFlags_);
      if (status_ != PAM_SUCCESS)
         safeLogToSyslog("pam_setcred", log::LogLevel::ERR, "pam_setcred failed: " + lastError());

      // call base
      PAM::close();
   }

private:
   std::string user_;
   core::system::Options environment_;
};

} // namespace system
} // namespace core
} // namespace rstudio

#endif // SERVER_CORE_SYSTEM_PAM_SESSION_HPP
