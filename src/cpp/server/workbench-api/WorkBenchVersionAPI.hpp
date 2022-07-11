/*
 * WorkBenchVersionAPI.hpp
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

#ifndef WORKBENCH_VERSION_API
#define WORKBENCH_VERSION_API
#include <core/http/AsyncConnection.hpp>
#include <string>

namespace rstudio {
namespace server {
namespace workbench_external_api {
namespace version{


void handleRequest(const std::string& current_version,
                   boost::shared_ptr<core::http::AsyncConnection> ptrConnection);

}
}
}
}
#endif