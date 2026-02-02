/*
 * FileReader.hpp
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
#ifndef SERVER_CORE_FILE_READER_HPP
#define SERVER_CORE_FILE_READER_HPP

#include <string>
#include <shared_core/Error.hpp>
#include <core/Result.hpp>

namespace rstudio {
namespace server_core {

class IFileReader
{
public:
   virtual ~IFileReader() = default;
   virtual core::Result<std::string> readString(const std::string& path) const = 0;
};

class FileSystemReader : public IFileReader
{
public:
   core::Result<std::string> readString(const std::string& path) const override;
};

} // namespace server_core
} // namespace rstudio

#endif // SERVER_CORE_FILE_READER_HPP
