/*
 * ActivationContextFile.cpp
 *
 * Copyright (C) 2009-17 by RStudio, Inc.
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

#include "ActivationContextFile.hpp"

#include <cstdio>

#include <iostream>

#include <boost/format.hpp>
#include <boost/scope_exit.hpp>

#include <core/Error.hpp>
#include <core/FilePath.hpp>
#include <core/StringUtils.hpp>
#include <core/DateTime.hpp>
#include <core/FileSerializer.hpp>

#include <core/http/Util.hpp>

#include <core/json/Json.hpp>

#include "ActivationOptions.hpp"
#include "ActivationVerifyConfig.hpp"

#include "limelm-config.h"

using namespace rstudio::core;

namespace rstudio {
namespace activation {

const char* ActivationContextFile::s_supportedCommands[] = {
      "activate-file",
      NULL
};

bool ActivationContextFile::loadData(const FilePath& dataDir)
{
   licenseFile_ = locateLicenseFile(dataDir);

   if (!licenseFile.exists())
      return false;

   licenseFile_ = licenseFile;
}

ActivationContextFile::ActivationContextFile()
{
}

FilePath ActivationContextFile::locateLicenseFile(const FilePath& dataDir)
{
   // check environment variable first, as it takes precedence
   std::string envFile core::system::getenv("RSTUDIO_LICENSE_FILE");
   if (!envFile.empty())
   {
      FilePath licenseFile(envFile);
      if (licenseFile.exists())
      {
         return licenseFile;
      }
   }

   // next, check the path of the executable itself
   FilePath licenseFile = findLicenseFile(exePath);
   if (licenseFile.exists())
      return licenseFile;

   // check user-level verify config file
   licenseFile = findLicenseFile(core::system::userSettingsPath(
                                        core::system::userHomePath("R_USER|HOME"),
                                        LICENSE_MANAGER_USER_VERIFY_CONFIG));
   if (licenseFile.exists())
      return licenseFile;

   // check admin-level verify config
   licenseFile = findLicenseFile(filePath(LICENSE_MANAGER_VERIFY_CONFIG).parent());
   if (licenseFile.exists())
      return licenseFile;
  
   // nothing found
   return FilePath();
}

// returns the path to the first license file found in the given directory, or an empty path
// if none were found
FilePath ActivationContextFile::findLicenseFile(const FilePath& searchDir)
{
   // ensure we're a directory
   if (!searchDir.isDirectory())
      return FilePath();
   
   // list the children of the search dir 
   std::vector<FilePath> children;
   Error error = searchDir.children(&children);

   // if an error occurred, we just treat the directory as empty
   if (error)
      return FilePath();
      
   // enumerate children and check for one with the appropriate extension
   for (std::vector<FilePath>::iterator it = children.begin(); it != children.end(); it++)
   {
      if (it->hasExtensionLowerCase(LICENSE_FILE_EXT))
      {
         return *it;
      }
   }

   // nothing found
   return FilePath();
}

int ActivationContextFile::status()
{
   // read the file (TODO: this will be very encrypted)
   
}

int ActivationContextFile::dispatchCommand(const std::string& command, const std::string& argument)
{
   if (command == "status")
   {
      return status();
   }
}

}

} // namespace rstudio
} // namespace activation
