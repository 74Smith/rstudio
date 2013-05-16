/*
 * PAMSession.hpp
 * 
 * Created by J.J. Allaire.
 * 
 * Copyright 2009-2012 RStudio Inc. All rights reserved.
 * 
 */

#ifndef LAUNCHER_PAM_SESSION_HPP
#define LAUNCHER_PAM_SESSION_HPP

#include <core/system/Pam.hpp>

#include <core/system/Environment.hpp>

// test on redhat with enclosure of rstudio profile

// should we try to get SIGTERM on stop so we can explicitly close
// PAM sessions (note this could interfere with timely shutdowns)
// -- perhaps change restart so it forces a shutdown?


namespace launcher {

class PAMSession : public core::system::PAM
{
public:
   PAMSession(const std::string& service, bool silent)
      : PAM(service, silent)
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
         LOG_ERROR_MESSAGE("pam_setcred failed: " + lastError().second);
         return status_;
      }

      // open session
      status_ = ::pam_open_session(pamh_, defaultFlags_);
      if (status_ != PAM_SUCCESS)
      {
         LOG_ERROR_MESSAGE("pam_open_session failed: " + lastError().second);
         return status_;
      }

      // get mapped user name;
      char* pUser = NULL;
      status_ = ::pam_get_item(pamh_, PAM_USER, (const void **)&pUser);
      if (status_ != PAM_SUCCESS)
      {
         LOG_ERROR_MESSAGE("pam_get_item failed: " + lastError().second);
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
         LOG_ERROR_MESSAGE("pam_close_session failed: " + lastError().second);

      // delete the credentials
      status_ = ::pam_setcred(pamh_, PAM_DELETE_CRED | defaultFlags_);
      if (status_ != PAM_SUCCESS)
         LOG_ERROR_MESSAGE("pam_setcred failed: " + lastError().second);

      // call base
      PAM::close();
   }

private:
   std::string user_;
   core::system::Options environment_;
};


} // namespace launcher

#endif // LAUNCHER_PAM_SESSION_HPP
