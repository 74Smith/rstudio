/*
 * PamSessions.hpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#ifndef LAUNCHER_PAM_SESSIONS_HPP
#define LAUNCHER_PAM_SESSIONS_HPP

#include <string>
#include <map>

#include <boost/utility.hpp>
#include <boost/asio/io_service.hpp>

#include <core/system/PAMSession.hpp>

namespace launcher {
   
class PamSessions : boost::noncopyable
{
public:
   PamSessions(boost::asio::io_service& ioService);

   boost::shared_ptr<core::system::PAMSession> sessionForUser(
                                                const std::string& username,
                                                const std::string& password);

   void userProcessExited(const std::string& username);
   
private:
  boost::asio::io_service& ioService_;
  typedef std::map<std::string, boost::shared_ptr<core::system::PAMSession> >
                                                                  SessionsMap;
  SessionsMap sessions_;
};

} // namespace launcher

#endif // LAUNCHER_PAM_SESSIONS

