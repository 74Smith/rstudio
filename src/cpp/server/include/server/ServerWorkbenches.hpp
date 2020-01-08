/*
 * ServerWorkbenches.hpp
 *
 * Copyright (C) 2020 by RStudio, Inc.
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

#ifndef SERVER_WORKBENCHES_HPP
#define SERVER_WORKBENCHES_HPP

#include <core/system/Types.hpp>

#include <server/ServerWorkbenchesOptions.hpp>

namespace rstudio {
namespace core {

class Error;

} // namespace core
} // namespace rstudio

namespace rstudio {
namespace server {
namespace workbenches {

core::system::Options workbenchOptions();
std::vector<std::string> workbenchSessionClusters();
std::set<std::string> workbenchSessionContainerImages();

core::Error initialize();

} // namespace workbenches
} // namespace server
} // namespace rstudio

#endif // SERVER_WORKBENCHES_HPP

