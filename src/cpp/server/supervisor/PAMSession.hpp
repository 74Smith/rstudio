/*
 * PAMSession.hpp
 * 
 * Created by J.J. Allaire.
 * 
 * Copyright 2009-2012 RStudio Inc. All rights reserved.
 * 
 */

#ifndef SUPERVISOR_PAM_SESSION_HPP
#define SUPERVISOR_PAM_SESSION_HPP

#include <core/system/Pam.hpp>


// rename rserver-nginx to rserver-http

// rename rserver-supervisor to rserver-launcher

// auth-pam-sessions-enabled requires the use of custom PAM profile, this
// profile needs to have pam_rootok

// validate the custom profile and pam_rootok

// eliminate the password cache/collect business

// are username and runAsUser ever different?

// see: http://www.freebsd.org/doc/en/articles/pam/pam-sample-appl.html
// should we map the PAM user and export the PAM environment (as
// the example above does)

// should we try to get SIGTERM on stop so we can explicitly close
// PAM sessions (note this could interfere with timely shutdowns)


namespace supervisor {

class PAMSession : public core::system::PAM
{
public:
   PAMSession(const std::string& service, bool silent)
      : PAM(service, silent)
   {
   }

   virtual int login(const std::string& username, const std::string& password)
   {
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

      return PAM_SUCCESS;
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

};


} // namespace supervisor

#endif // SUPERVISOR_PAM_SESSION_HPP
