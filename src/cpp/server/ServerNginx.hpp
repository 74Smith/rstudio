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

namespace core {
   class Error;
}

namespace server {
namespace nginx {

core::Error initialize();

} // namespace nginx
} // namespace server

#endif // SERVER_NGINX_HPP


