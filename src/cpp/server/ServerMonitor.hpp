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

namespace rstudio {
namespace core {
   class Error;
}
}

namespace rstudio {
namespace server {
namespace monitor {

core::Error initialize();

} // namespace monitor
} // namespace server
} // namespace rstudio

#endif // SERVER_MONITOR_HPP

