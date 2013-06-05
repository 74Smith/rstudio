/*
 * ServerMonitor.hpp
 * 
 * Created by J.J. Allaire.
 * 
 * Copyright 2009 RStudio Inc. All rights reserved.
 * 
 */


#ifndef SERVER_MONITOR_HPP
#define SERVER_MONITOR_HPP

namespace core {
   class Error;
}

namespace server {
namespace monitor {

core::Error initialize();

} // namespace monitor
} // namespace server

#endif // SERVER_MONITOR_HPP

