/*
 * PyVersionsScanner.cpp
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

#include <server_core/PyVersionsScanner.hpp>

#include <core/system/Process.hpp>

namespace rstudio {
namespace core {

std::vector<py_util::PyVersion> PyVersionsScanner::getPyVersions(std::vector<py_util::PythonPath> pathsToSearch)
{
   if (!cachedVersions_.empty())
   {
      return cachedVersions_;
   }

   for (const auto& p : pathsToSearch)
   {
      // For a directory containing multiple folders, each with a different Python version
      // like /opt/python/<VERSIONS>, look for a python binary under each folder.
      // We only search 1 level deep
      if(p.multipleVersions)
      {
         FilePath dir(p.path);
         if (!dir.exists() && !dir.isDirectory())
         {
            LOG_DEBUG_MESSAGE("PyVersionsScanner: " + p.path + " does not exist or is not a directory. Skipping");
            continue;
         }

         std::vector<FilePath> children;
         Error error = dir.getChildren(children);
         if (error)
         {
            error.addProperty("PyVersionsScanner", "Error getting children of directory " + p.path + ". Skipping");
            LOG_ERROR(error);
            continue;
         }

         for (const auto& c : children)
         {
            for (const auto& b : p.relativeBinaryPaths)
            {
               if (detectPyVersion(c.getAbsolutePath() + b))
               {
                   // if we've successfully found one valid binary, stop searching
                   // this path to avoid duplicates
                   break;
               }
            }
         }
      }
      else
      {
         for (const auto& b : p.relativeBinaryPaths)
         {
            if (detectPyVersion(p.path + b))
            {
                // if we've successfully found one valid binary, stop searching
                // this path to avoid duplicates
                break;
            }
         }
      }
   }

   return cachedVersions_;
}

std::vector<py_util::PyVersion> PyVersionsScanner::getCachedPyVersions()
{
   return cachedVersions_;
}

bool PyVersionsScanner::detectPyVersion(const std::string& pythonBinPath,
                                        bool shouldCache)
{
   py_util::PyVersion version;
   FilePath path(pythonBinPath);
   std::string error;
   return detectPyVersion(path,
                          &version,
                          &error,
                          shouldCache);
}

bool PyVersionsScanner::detectPyVersion(const core::FilePath& pythonBinPath,
                                        core::py_util::PyVersion* pVersion,
                                        std::string* pErrMsg,
                                        bool shouldCache)
{
   if (!pythonBinPath.exists())
   {
      LOG_DEBUG_MESSAGE("PyVersionsScanner: " + pythonBinPath.getAbsolutePath() + " does not exist");
      return false;
   }

   std::string pyVersion;
   system::ProcessResult result;
   std::string pyCommand = pythonBinPath.getAbsolutePath() + " --version";

   Error error = runCommand(pyCommand, system::ProcessOptions(), &result);
   if (error)
   {
      LOG_ERROR(error);
      *pErrMsg = "PyVersionsScanner: Error checking Python version (" + pyCommand +
                 "), " + error.getSummary();
      LOG_INFO_MESSAGE(*pErrMsg);
      return false;
   }

   // --version info prints to stdout in python >= 3.4
   std::string output = result.stdOut;
   boost::algorithm::trim(output);
   if (output.empty())
   {
      // --version info prints to stderr in python < 3.4
      output = result.stdErr;
      boost::algorithm::trim(output);
      if (output.empty())
      {
         *pErrMsg = "PyVersionsScanner: " + pyCommand + ": did not return any stdout or stderr output. exitcode: " + std::to_string(result.exitStatus);
         LOG_DEBUG_MESSAGE(*pErrMsg);
         return false;
      }
   }

   py_util::PyVersionNumber pyNum;
   if (!pyNum.parse(output))
   {
      *pErrMsg = "PyVersionsScanner: " + pyCommand + ": did not return expected version format: `Python X.Y.Z`. Returned: " + output;
      LOG_DEBUG_MESSAGE(*pErrMsg);
      return false;
   }

   *pVersion = py_util::PyVersion(pythonBinPath, pyNum);
   LOG_INFO_MESSAGE("PyVersionsScanner: Found Python version " + std::string(pyNum) + " at " + pythonBinPath.getAbsolutePath());
   if (shouldCache)
      cachedVersions_.push_back(*pVersion);

   return true;
}

} // core
} // rstudio
