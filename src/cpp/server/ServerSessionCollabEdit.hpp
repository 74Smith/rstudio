/*
 * ServerSessionCollabEdit.hpp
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

#ifndef SERVER_SESSION_COLLAB_EDIT_HPP
#define SERVER_SESSION_COLLAB_EDIT_HPP

namespace rstudio {
namespace core {
   class Error;
}
}
 
namespace rstudio {
namespace server {
namespace collab {

core::Error initialize();

} // namespace collab
} // namespace server
} // namespace rstudio

#endif

