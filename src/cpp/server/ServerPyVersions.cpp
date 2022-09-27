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

Error scanPyVersions()
{
   LOCK_MUTEX(s_versionsMutex)
   {
      LOG_DEBUG_MESSAGE("creating new Python version scanner");
      s_scanner.reset(new PyVersionsScanner());

      std::vector<core::py_util::PythonPath> pyPathsToSearch;
      pyPathsToSearch.emplace_back("/usr", false);


      LOG_DEBUG_MESSAGE("searching /usr");
      std::vector<py_util::PyVersion> versions = s_scanner->getPyVersions(pyPathsToSearch);


      LOG_DEBUG_MESSAGE("writing versions of size " + std::to_string(versions.size()));
      return py_util::writePyVersionsToFile(server::getServerPathOption(kPyVersionsPath), versions);
   }
   END_LOCK_MUTEX

   return Success();
}

} //anonymous namespace

Error initialize()
{
   LOG_DEBUG_MESSAGE("Initializing Python version scanner");
   Error error = scanPyVersions();
   if (error)
      LOG_ERROR(error);

   if (core::system::effectiveUserIsRoot())
   {
      // ensure versions file is owned by the server user
      // this ensures that it can be written to even when we drop privilege
      system::User serverUser;
      error = system::User::getUserFromIdentifier(options().serverUser(), serverUser);

      server::getServerPathOption(kPyVersionsPath).changeOwnership(serverUser);
      if (error)
      {
         error.addProperty("description",
                           "Could not change owner for path " + server::getServerPathOption(kPyVersionsPath).getAbsolutePath() +
                              ". Is root squash enabled?");
         LOG_ERROR(error);
      }
   }

   return Success();
}

} // namespace py_versions
} // namespace server
} // namespace rstudio
