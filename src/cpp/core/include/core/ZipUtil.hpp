/*
 * ZipUtil.cpp
 *
 * Copyright (C) 2025 by Posit Software, PBC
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

#ifndef CORE_ZIPUTIL_HPP
#define CORE_ZIPUTIL_HPP

#include <shared_core/Error.hpp>

namespace rstudio {
namespace core {

class FilePath;

} // namespace core
} // namespace rstudio
 
namespace rstudio {
namespace core {
namespace zip {

Error createZip(const FilePath& folderPath,
                  const std::string& zipFileName,
                  bool includeRootFolder = true);

} // namespace zip
} // namespace core
} // namespace rstudio

#endif
