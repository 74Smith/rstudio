/*
 * PyVersionsPosix.hpp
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

#ifndef CORE_PY_UTIL_PY_VERSIONS_POSIX_HPP
#define CORE_PY_UTIL_PY_VERSIONS_POSIX_HPP

#include <string>

#include <boost/regex.hpp>

#include <core/RegexUtils.hpp>
#include <shared_core/FilePath.hpp>
#include <shared_core/json/Json.hpp>
#include <shared_core/SafeConvert.hpp>

namespace rstudio {
namespace core {
namespace py_util {

struct PythonPath
{
   std::string path;

   // Set multipleVersions to false when the path is to a folder with a single python install
   // ex: /usr/bin/python or /usr/local/bin/python3
   // Set multipleVersions to true when the path is to a folder with multiple python version folders
   // ex: /opt/python/3.7.14/bin/python3 or more generally /opt/python/<version>/bin/python
   bool multipleVersions = false;
   std::vector<std::string> relativeBinaryPaths;

   PythonPath(std::string pathString, bool shouldSearchRecursively = false)
      : path(pathString),
        multipleVersions(shouldSearchRecursively),
        relativeBinaryPaths({ "/bin/python", "/bin/python3" })
   {
   }

   PythonPath(std::string pathString, bool shouldSearchRecursively, std::vector<std::string> binaryPaths)
      : path(pathString),
        multipleVersions(shouldSearchRecursively),
        relativeBinaryPaths(binaryPaths)
   {
   }
};

class PyVersionNumber
{
public:
   PyVersionNumber()
      : versionMajor_(0), versionMinor_(0), versionPatch_(0)
   {
   }

   PyVersionNumber(int major, int minor, int patch)
      : versionMajor_(major), versionMinor_(minor), versionPatch_(patch)
   {
   }

public:
   bool parse(const std::string& number);

   bool empty() const { return versionMajor_ == 0; }

   int versionMajor() const { return versionMajor_; }
   int versionMinor() const { return versionMinor_; }
   int versionPatch() const { return versionPatch_; }

   bool operator<(const PyVersionNumber& other) const;
   bool operator==(const PyVersionNumber& other) const;
   bool operator!=(const PyVersionNumber& other) const;
   operator std::string() const;

private:
   int versionMajor_;
   int versionMinor_;
   int versionPatch_;
};

class PyVersion
{
public:
   PyVersion()
      : version_(),
        path_()
   {}

   PyVersion(const core::FilePath& path, const PyVersionNumber& version)
   {
      setPath(path);
      setVersion(version);
   }

   void setPath(const core::FilePath& path)
   {
      path_ = path;
   }

   core::FilePath path() const { return path_; }

   void setVersion(const PyVersionNumber& version)
   {
      version_ = version;
   }

   const PyVersionNumber& version() const { return version_; }


   bool operator==(const PyVersion& other) const
   {
      return version() == other.version() &&
             path().getAbsolutePath() == other.path().getAbsolutePath();
   }

private:
   PyVersionNumber version_;
   core::FilePath path_;
};

json::Object pyVersionToJson(const py_util::PyVersion& version);

py_util::PyVersion pyVersionFromJson(const json::Object& versionJson);

Error pyVersionsFromJson(const json::Array& versionsJson,
                        std::vector<py_util::PyVersion>* pVersions);

json::Array versionsToJson(const std::vector<py_util::PyVersion>& versions);

Error writePyVersionsToFile(const FilePath& filePath,
                          const std::vector<py_util::PyVersion>& versions);

Error readPyVersionsFromFile(const FilePath& filePath,
                            std::vector<py_util::PyVersion>* pVersions);

Error validatedReadPyVersionsFromFile(const FilePath& filePath,
                                     std::vector<py_util::PyVersion>* pVersions);

} // namespace py_util
} // namespace core
} // namespace rstudio

#endif // CORE_PY_UTIL_PY_VERSIONS_POSIX_HPP
