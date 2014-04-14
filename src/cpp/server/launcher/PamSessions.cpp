/*
 * PamSessions.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#include "PamSessions.hpp"

#include <boost/function.hpp>
#include <boost/bind.hpp>
#include <boost/make_shared.hpp>

#include <core/Error.hpp>
#include <core/Log.hpp>

#include <core/system/PosixSystem.hpp>

#include "LauncherOptions.hpp"

using namespace core ;

namespace launcher {

namespace {

// utility to execute a priviliged operation
void executePrivileged(boost::function<void()> func)
{
   using namespace core::system;
   Error error = restorePriv();
   if (error)
      LOG_ERROR(error);

   func();

   error = temporarilyDropPriv(launcher::options().serverUser());
   if (error)
      LOG_ERROR(error);
}

} // anonymous namespace

PamSessions::PamSessions(boost::asio::io_service& ioService)
   : ioService_(ioService)
{
}

boost::shared_ptr<core::system::PAMSession> PamSessions::sessionForUser(
                                             const std::string& username,
                                             const std::string& password)
{
   // initiate a PAM session
   using namespace core::system;
   boost::shared_ptr<core::system::PAMSession> pPAM =
         boost::make_shared<PAMSession>(options().pamProfile(), false);

   // login (assume priv first)
   executePrivileged(boost::bind(&PAMSession::login, pPAM, username, password));
   if (pPAM->status() != PAM_SUCCESS)
      return boost::shared_ptr<PAMSession>();

   // retain the session
   sessions_[username] = pPAM;

   // return the session
   return pPAM;
}

void PamSessions::userProcessExited(const std::string& username)
{
   // find the session
   using namespace core::system;
   SessionsMap::iterator it = sessions_.find(username);
   if (it != sessions_.end())
   {
      // close it
      boost::function<void()> closePAM = boost::bind(&PAMSession::close,
                                                     it->second);
      executePrivileged(closePAM);

      // remove it from our list
      sessions_.erase(it);
   }
}

} // namespace launcher
