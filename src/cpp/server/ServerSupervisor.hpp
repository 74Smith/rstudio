/*
 * ServerSupervisor.hpp
 * 
 * Created by J.J. Allaire.
 * 
 * Copyright 2009 RStudio Inc. All rights reserved.
 * 
 */

#ifndef SERVER_SUPERVISOR_HPP
#define SERVER_SUPERVISOR_HPP

namespace core {
   class Error;
}

namespace server {
namespace supervisor {

core::Error initialize();

} // namespace supervisor
} // namespace server

#endif // SERVER_SUPERVISOR_HPP

