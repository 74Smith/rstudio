/*
 * ServerNginx.hpp
 * 
 * Created by J.J. Allaire.
 * 
 * Copyright 2009 RStudio Inc. All rights reserved.
 * 
 */

#ifndef SERVER_NGINX_HPP
#define SERVER_NGINX_HPP

namespace rstudio {
namespace core {
   class Error;
}
}

namespace rstudio {
namespace server {
namespace nginx {

core::Error initialize();
bool reloadConfiguration();

} // namespace nginx
} // namespace server
} // namespace rstudio

#endif // SERVER_NGINX_HPP


