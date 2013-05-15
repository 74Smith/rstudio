/*
 * ServerAdmin.hpp
 * 
 * Created by J.J. Allaire.
 * 
 * Copyright 2009 RStudio Inc. All rights reserved.
 * 
 */


#ifndef SERVER_ADMIN_HPP
#define SERVER_ADMIN_HPP

namespace core {
   class Error;
}

namespace server {
namespace admin {

core::Error initialize();

} // namespace admin
} // namespace server

#endif // SERVER_ADMIN_HPP

