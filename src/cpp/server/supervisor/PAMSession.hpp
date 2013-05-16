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

// see: http://www.freebsd.org/doc/en/articles/pam/pam-sample-appl.html

// should we map the PAM user and export the PAM environment (as
// the example above does)

// should we provide an easy path for using PAM sessions even when
// we aren't autenticating with PAM?

// should we provide to ALWAYS call the supervisor in pro mode
// (for testing). this would require the sufficient rootok setting
// but we should be able to sniff for that. this would require a special
// rstudio-supervisor profile since rootok can't be in the core profile

// do we need a way to surface PAM error messages into the web ui
// (i.e. for pam_acct_mgmt)

// investigate all of the PAM apis more deeply

// docs for pam_setcred say it should be done after initgroups, however
// the example above doesn't do this and I believe either login or ssh
// doesn't do it -- investigate

// do some hardcore testing of process quit/switch under supervisor
// do some scenarios cause us to collect the pasword too soon and not work
// the dance we do around no retries seems a bit risky, probe this a bit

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
