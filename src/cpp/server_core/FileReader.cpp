/*
 * FileReader.cpp
 *
 * Copyright (C) 2026 by Posit Software, PBC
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

#include <server_core/FileReader.hpp>

#include <core/FileSerializer.hpp>
#include <shared_core/FilePath.hpp>

namespace rstudio {
namespace server_core {

core::Result<std::string> FileSystemReader::readString(const std::string& path) const
{
   std::string content;
   core::Error error = core::readStringFromFile(core::FilePath(path), &content);
   if (error)
      return core::Unexpected(error);
   return content;
}

} // namespace server_core
} // namespace rstudio
