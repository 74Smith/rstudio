/*
 * ServerSessionExec.hpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#ifndef SERVER_SESSION_EXEC_HPP
#define SERVER_SESSION_EXEC_HPP

namespace core {
   class Error;
}

namespace server {
namespace session_exec {
   
core::Error initialize();

} // namespace session_exec
} // namespace server

#endif // SERVER_SESSION_EXEC_HPP

