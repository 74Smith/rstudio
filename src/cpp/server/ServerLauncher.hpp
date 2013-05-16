/*
 * ServerLauncher.hpp
 * 
 * Created by J.J. Allaire.
 * 
 * Copyright 2009 RStudio Inc. All rights reserved.
 * 
 */

#ifndef SERVER_LAUNCHER_HPP
#define SERVER_LAUNCHER_HPP

namespace core {
   class Error;
}

namespace server {
namespace launcher {

core::Error initialize();

} // namespace launcher
} // namespace server

#endif // SERVER_LAUNCHER_HPP

