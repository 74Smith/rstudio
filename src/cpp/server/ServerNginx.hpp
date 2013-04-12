/*
 * ServerNginx.hpp
 * 
 * Created by J.J. Allaire.
 * 
 * Copyright 2009 RStudio Inc. All rights reserved.
 * 
 */

namespace core {
   class Error;
}

namespace server {
namespace nginx {

core::Error initialize();

} // namespace nginx
} // namespace server

