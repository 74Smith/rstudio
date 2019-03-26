/*
 * ServerMultiSession.hpp
 * 
 * Created by J.J. Allaire.
 * 
 * Copyright 2009 RStudio Inc. All rights reserved.
 * 
 */


#ifndef SERVER_MULTI_SESSION_HPP
#define SERVER_MULTI_SESSION_HPP

#define kSessionBaseUrlHeader "X-RStudio-Base-Address"
#define kBaseAddressCookie    "rs-base-address"

namespace rstudio {
namespace core {
   class Error;
}
}

namespace rstudio {
namespace server {
namespace multi_session {

core::Error initialize();

} // namespace multi_sessoin
} // namespace server
} // namespace rstudio

#endif // SERVER_MULTI_SESSION_HPP

