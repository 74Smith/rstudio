/*
 * ServerPyVersions.cpp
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

#include "ServerPyVersions.hpp"

#include <shared_core/Error.hpp>
#include <core/Thread.hpp>

#include <server/ServerOptionsOverlay.hpp>
#include <server_core/PyVersionsScanner.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace py_versions {

namespace {

boost::mutex s_versionsMutex;
boost::shared_ptr<PyVersionsScanner> s_scanner;
std::string s_pyVersionsPath;

Error scanPyVersions()
{
    Error error = Success();
    LOCK_MUTEX(s_versionsMutex)
    {
        std::string rVersionsPath = server::getServerPathOption(kRVersionsPath).getAbsolutePath();
        s_pyVersionsPath = rVersionPathToPyVersionPath(rVersionsPath);
        if (s_pyVersionsPath.empty())
        {
          error = Error("Invalid r-versions filename",
                      1,
                      "r-versions-path (" + rVersionsPath + ") must point to file named \"r-versions\". Aborting Python scanning",
                      ERROR_LOCATION);
        }
        else
        {
          s_scanner.reset(new PyVersionsScanner());

          // Search some default python locations
          // @TODO: cmanning will want to read these locations from a config file at some point
          std::vector<core::py_util::PythonPath> pyPathsToSearch;
          pyPathsToSearch.emplace_back("/usr");
          pyPathsToSearch.emplace_back("/usr/local");
          pyPathsToSearch.emplace_back("/opt/python", true);

          std::vector<py_util::PyVersion> versions = s_scanner->getPyVersions(pyPathsToSearch);

          return py_util::writePyVersionsToFile(FilePath(s_pyVersionsPath), versions);
        }
    }
    END_LOCK_MUTEX

    return error;
}

} //anonymous namespace

bool reloadConfiguration()
{
   LOG_INFO_MESSAGE("Reloading Python versions configuration...");

   Error error = scanPyVersions();
   if (error)
   {
      LOG_ERROR_MESSAGE("Failed to reload Python versions configuration");
      LOG_ERROR(error);
   }
   else
   {
      LOG_INFO_MESSAGE("Successfully reloaded Python versions configuration");
   }

   return !static_cast<bool>(error);
}

std::string rVersionPathToPyVersionPath(std::string rVersionsPath)
{
    // Change the r-versions file at the end of the path to py-versions
    // The user-confgurable path of /r-versions/r-versions becomes /r-versions/py-versions
    boost::regex re("(r-versions)$");
    if (regex_utils::search(rVersionsPath, re))
    {
        return boost::regex_replace(rVersionsPath, re, "py-versions");
    }

    return "";
}

Error initialize()
{
   Error error = scanPyVersions();
   if (error)
      LOG_ERROR(error);

   if (core::system::effectiveUserIsRoot())
   {
      // ensure versions file is owned by the server user
      // this ensures that it can be written to even when we drop privilege
      system::User serverUser;
      error = system::User::getUserFromIdentifier(options().serverUser(), serverUser);

      FilePath pyVersions(rVersionPathToPyVersionPath(server::getServerPathOption(kRVersionsPath).getAbsolutePath()));
      pyVersions.changeOwnership(serverUser);
      if (error)
      {
         error.addProperty("description",
                           "Could not change owner for path " + pyVersions.getAbsolutePath() +
                              ". Is root squash enabled?");
         LOG_ERROR(error);
      }
   }

   return Success();
}

std::vector<core::py_util::PyVersion> getCachedVersions()
{
   std::vector<core::py_util::PyVersion> versions;

   LOCK_MUTEX(s_versionsMutex)
   {
      if (s_scanner)
         versions = s_scanner->getCachedPyVersions();
   }
   END_LOCK_MUTEX

   return versions;
}

} // namespace py_versions
} // namespace server
} // namespace rstudio
