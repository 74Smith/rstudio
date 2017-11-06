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
#include <core/system/Environment.hpp>
#include <core/system/System.hpp>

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
   core::FilePath licenseFile = locateLicenseFile(dataDir);

   if (!licenseFile.exists())
      return false;

   // remember the license file
   licenseFile_ = licenseFile;

   // parse the file
   boost::shared_ptr<LicenseFile> pLicenseFile(new LicenseFile());
   loadStatus_ = pLicenseFile->loadLicenseFile(licenseFile_);
   if (loadStatus_ == LF_OK)
   {
      data_ = pLicenseFile;
   }
   return true;
}

ActivationContextFile::ActivationContextFile()
{
}

ActivationContextFile::~ActivationContextFile()
{
}

FilePath ActivationContextFile::locateLicenseFile(const FilePath& dataDir)
{
   // check environment variable first, as it takes precedence
   std::string envFile(core::system::getenv("RSTUDIO_LICENSE_FILE"));
   if (!envFile.empty())
   {
      FilePath licenseFile(envFile);
      if (licenseFile.exists())
      {
         return licenseFile;
      }
   }

   // next, check the path of the executable itself
   FilePath licenseFile = findLicenseFile(dataDir);
   if (licenseFile.exists())
      return licenseFile;

   // check user-level verify config file
   licenseFile = findLicenseFile(core::system::userSettingsPath(
                                        core::system::userHomePath("R_USER|HOME"),
                                        LICENSE_MANAGER_USER_VERIFY_CONFIG));
   if (licenseFile.exists())
      return licenseFile;

   // check admin-level verify config
   licenseFile = findLicenseFile(FilePath(LICENSE_MANAGER_VERIFY_CONFIG).parent());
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
   FilePath candidate;
   for (std::vector<FilePath>::iterator it = children.begin(); it != children.end(); it++)
   {
      if (it->hasExtensionLowerCase(LICENSE_FILE_EXT))
      {
         // it'd be unusual to find two license files in the same directory,
         // but if we do, select the most recent
         if (!candidate.exists() || it->lastWriteTime() > candidate.lastWriteTime())
         {
            candidate = *it;
         }
      }
   }

   // return candidate, if any
   return candidate;
}

HRESULT ActivationContextFile::getFeatureValue(const PLATFORM_CHAR* name,
                                           PLATFORM_CHAR* buffer,
                                           int bufSize)
{
   std::string value;
   if (data_)
   {
      value = data_->featureValue(name);
   }

   // if the buffer's too small to hold the value, return the required buffer size
   if (static_cast<size_t>(bufSize) < value.size())
   {
      return value.size() + 1;
   }

   // fill in the buffer from the string data
   ::memcpy(buffer, value.c_str(), value.size());   

   return LF_OK;
}

std::string ActivationContextFile::getProductKey()
{
   if (data_)
      return data_->productKey();
   return "";
}

uint32_t ActivationContextFile::obtainHandle()
{
   // no handle is needed for file-based contexts
   return 0;
}

HRESULT ActivationContextFile::licenseStatus()
{
   if (loadStatus_ == LF_OK && data_)
      return data_->isGenuine();
   return loadStatus_;
}


int ActivationContextFile::status()
{
   HRESULT status = licenseStatus();
   if (status != LF_OK)
   {
      // most license file issues go through this codepath
      std::cerr << errorMessage(status) << std::endl;
   }
   else
   {
      // license file is OK (note that reportActivatedStatus validates
      // expiration for us)
      reportActivatedStatus();
   }

   return EXIT_SUCCESS;
}

int ActivationContextFile::deactivate()
{
   return EXIT_SUCCESS;
}

int ActivationContextFile::verify(bool verbose)
{
   HRESULT status = licenseStatus();
   json::Object statusJson;
   if (status == LF_OK)
   {
      statusJson = buildActivatedStatus(verbose);
   }
   else
   {
      // see if we have a product key
      bool hasProductKey = false;
      if (data_)
      {
         hasProductKey = !data_->productKey().empty();
      }
      statusJson["status"] = "expired";
      statusJson["has-key"] = hasProductKey;
      statusJson["has-trial"] = false;
   }

   // add timestamp
   statusJson["ts"] = date_time::millisecondsSinceEpoch();

   // serialize the json into a message
   return emitSignedJson(statusJson) ? EXIT_SUCCESS : EXIT_FAILURE;
}

int ActivationContextFile::acquireLease()
{
   return EXIT_SUCCESS;
}

int ActivationContextFile::activateFile()
{
   return EXIT_SUCCESS;
}

int ActivationContextFile::dispatchCommand(const std::string& command, const std::string& argument)
{
   if (command == "status")
   {
      return status();
   }
   else if (command == "verify")
   {
      return verify(true);
   }
   else if (command == "acquire-lease")
   {
      return acquireLease();
   }
   else if (command == "activate-file")
   {
      return activateFile();
   }
   else if (command == "deactivate")
   {
      return deactivate();
   }
   return EXIT_SUCCESS;
}

HRESULT ActivationContextFile::pdetsFromPath(const char* path)
{
   // no product details file needed for license files
   return LF_OK;
}

void ActivationContextFile::setProxy(const std::string& proxy)
{
   // no proxy needed for license files
}

std::string ActivationContextFile::errorMessage(HRESULT status)
{
   // return an appropriate error message for the given error; they're somewhat
   // vague as a light defense against forgery
   switch(status)
   {
      case LF_E_OPEN:
         return "The license file could not be opened. Please ensure that its permissions "
                "are correct.";

      case LF_E_PARSE:
         return "The contents of the license file could not be parsed. Please obtain an "
                "up to date license file from RStudio.";

      case LF_E_EXPIRED:
         return "The license has expired. Please obtain a new license file from RStudio Customer "
                "Support.";

      case LF_E_PRODUCT:
         return "The license file does not apply to this RStudio product.";

      case LF_E_FIELDS:
         return "The license file does not contain the correct fields.";

      case LF_E_DATES:
         return "The license file does not specify valid dates.";

      case LF_E_NOT_LICENSE:
         return "The file specified does not appear to be an RStudio license file.";

      case LF_E_HMAC:
           return "An error occurred while validating the license file.";

      case LF_E_SIGNATURE:
           return "The license file is invalid.";

      case LF_E_DECODE:
           return "The content in the license file is not in the correct format.";

      case LF_E_DECRYPT:
           return "The license data could not be read.";

      case LF_E_LENGTH:
           return "The license file is missing information.";
   }
   return "Unknown error.";
}


} // namespace rstudio
} // namespace activation
