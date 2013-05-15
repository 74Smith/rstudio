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

namespace supervisor {

class PAMSession : public core::system::PAM
{
public:
   explicit PAMSession(bool silent)
      : PAM(silent)
   {
   }

   virtual int login(const std::string &username, const std::string &password)
   {
      // call base
      int status = PAM::login(username, password);
      if (status != PAM_SUCCESS)
         return status;


      return PAM_SUCCESS;
   }

   virtual void close()
   {
      // call base
      PAM::close();
   }

};


} // namespace supervisor

#endif // SUPERVISOR_PAM_SESSION_HPP
