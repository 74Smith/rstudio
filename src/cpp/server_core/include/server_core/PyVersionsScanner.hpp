/*
 * PyVersionsScanner.hpp
 *
 * Copyright (C) 2022 by Posit Software, PBC
 *
 * Unless you have received this program directly from Posit Software pursuant
 * to the terms of a commercial license agreement with Posit Software, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

#ifndef PY_VERSIONS_SCANNER_HPP
#define PY_VERSIONS_SCANNER_HPP

#include <core/py_util/PyVersionsPosix.hpp>

namespace rstudio {
namespace core {

class PyVersionsScanner
{
public:
   PyVersionsScanner()
      : cachedVersions_()
   {}

   // scans for python versions and returns any that were found
   // subsequent calls return cached versions found in initial scan
   std::vector<py_util::PyVersion> getPyVersions(std::vector<py_util::PythonPath> pathsToSearch);
   std::vector<py_util::PyVersion> getCachedPyVersions();

   bool detectPyVersion(const std::string& pythonBinPath, bool shouldCache = true);
   bool detectPyVersion(const core::FilePath& rScriptPath,
                        core::py_util::PyVersion* pVersion,
                        std::string* pErrMsg,
                        bool shouldCache = true);

private:
   std::vector<py_util::PyVersion> cachedVersions_;
};

} // namespace core
} // namespace rstudio

#endif // PY_VERSIONS_SCANNER_HPP
