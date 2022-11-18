/*
 * ServerPyVersions.hpp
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

#ifndef SERVER_PY_VERSIONS_HPP
#define SERVER_PY_VERSIONS_HPP

#include <shared_core/FilePath.hpp>
#include <core/json/JsonRpc.hpp>
#include <core/py_util/PyVersionsPosix.hpp>

namespace rstudio {
namespace core {
   class Error;
}
}

namespace rstudio {
namespace server {
namespace py_versions {

core::Error initialize();
bool reloadConfiguration();
std::string rVersionPathToPyVersionPath(std::string rVersionsPath);

std::vector<core::py_util::PyVersion> getCachedVersions();

} // namespace py_versions
} // namespace server
} // namespace rstudio

#endif // SERVER_PY_VERSIONS_HPP
