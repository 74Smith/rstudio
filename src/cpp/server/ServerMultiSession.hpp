/*
 * ServerMultiSession.hpp
 *
 * Copyright (C) 2022 by RStudio, PBC
 *
 * Unless you have received this program directly from RStudio pursuant
 * to the terms of a commercial license agreement with RStudio, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */


#ifndef SERVER_MULTI_SESSION_HPP
#define SERVER_MULTI_SESSION_HPP

#define kSessionBaseUrlHeader "X-RStudio-Base-Address"
#define kBaseAddressCookie    "rs-base-address"
#define kServerHomepagePath   "/home"

namespace rstudio {
namespace core {
   class Error;
}
}

namespace rstudio {
namespace server {
namespace multi_session {

core::Error initialize();

} // namespace multi_session
} // namespace server
} // namespace rstudio

#endif // SERVER_MULTI_SESSION_HPP

