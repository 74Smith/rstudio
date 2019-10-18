/*
 * ActivationContextFile.cpp
 *
 * Copyright (C) 2009-19 by RStudio, Inc.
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

#include <gsl/gsl>

#include "LicenseFileKey.hpp"
#include "LicenseFileTrial.hpp"

#include <boost/format.hpp>
#include <boost/scope_exit.hpp>
#include <boost/make_shared.hpp>
#include <boost/asio/io_service.hpp>
#include <boost/asio/signal_set.hpp>

#include <core/DateTime.hpp>
#include <core/FileSerializer.hpp>

#include <core/http/Util.hpp>

#include <core/system/Environment.hpp>
#include <core/system/System.hpp>
#ifndef _WIN32
#include <core/system/FileMode.hpp>
#endif

#include "ActivationOptions.hpp"
#include "ActivationVerifyConfig.hpp"

#include "limelm-config.h"
#include "ActivationResult.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace activation {

const char* ActivationContextFile::s_supportedCommands[] = {
      "activate-file",
      nullptr
};

bool ActivationContextFile::loadData(const FilePath& dataDir)
{
   core::FilePath licenseFile = locateLicenseFile(dataDir);

   if (!licenseFile.exists())
      return false;

   // remember the license file
   licenseFile_ = licenseFile;

   // parse the file
   boost::shared_ptr<LicenseFile> pLicenseFile;
   loadStatus_ = LicenseFile::loadLicenseFile(licenseFile_, &pLicenseFile);
   if (loadStatus_ == LF_OK)
   {
      pLicenseData_ = pLicenseFile;
   }
   return true;
}

ActivationContextFile::ActivationContextFile() = default;

ActivationContextFile::~ActivationContextFile() = default;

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
                                        LICENSE_MANAGER_USER_VERIFY_CONFIG,
                                        false /*ensureDirectory*/));
   if (licenseFile.exists())
      return licenseFile;

   // check admin-level verify config
   licenseFile = findLicenseFile(adminVerifyConfigPath(false).getParent());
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
   Error error = searchDir.getChildren(children);

   // if an error occurred, we just treat the directory as empty
   if (error)
      return FilePath();
      
   // enumerate children and check for one with the appropriate extension
   FilePath candidate;
   for (auto &it : children)
   {
      if (it.hasExtensionLowerCase(LICENSE_FILE_EXT))
      {
         // it'd be unusual to find two license files in the same directory,
         // but if we do, select the most recent
         if (!candidate.exists() || it.getLastWriteTime() > candidate.getLastWriteTime())
         {
            candidate = it;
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
   PLATFORM_STR key(name);
   PLATFORM_STR value;
   if (platformToUtf8(key) == "license-file")
   {
      value = utf8ToPlatform(licenseFile_.getAbsolutePath());
   }
   else if (pLicenseData_)
   {
      value = utf8ToPlatform(pLicenseData_->feature(platformToUtf8(name)));
   }

   // per TA_GetFeatureValue docs, if bufSize is zero, caller is requesting
   // size of required buffer including terminating \0
   if (bufSize == 0)
   {
      return gsl::narrow_cast<HRESULT>(value.size() + 1);
   }

   // if the buffer's too small to hold the value, return the required buffer size
   if (static_cast<size_t>(bufSize) < value.size())
   {
      return gsl::narrow_cast<HRESULT>(value.size() + 1);
   }

   // fill in the buffer from the string data
   ::memcpy(buffer, value.c_str(), value.size() * sizeof(PLATFORM_CHAR));

   return LF_OK;
}

std::string ActivationContextFile::getProductKey()
{
   // get product key from license file (if it's a key file)
   boost::shared_ptr<LicenseFileKey> pKey = 
      boost::dynamic_pointer_cast<LicenseFileKey>(pLicenseData_);
   if (pKey)
      return pKey->productKey();

   // no product key
   return "";
}

uint32_t ActivationContextFile::obtainHandle()
{
   // no handle is needed for file-based contexts
   return 0;
}

HRESULT ActivationContextFile::licenseStatus()
{
   if (loadStatus_ == LF_OK && pLicenseData_)
      return pLicenseData_->isGenuine();
   return loadStatus_;
}

int ActivationContextFile::reportStatus()
{
   LicenseType type = pLicenseData_->licenseType();
   if (type == LicenseType::LicenseTypeFull)
   {
      reportActivatedStatus(false);
   }
   else if (type == LicenseType::LicenseTypeTrial)
   {
      reportEvaluationStatus(false);
   }
   else
   {
      result().reportSuccess();
   }
   return EXIT_SUCCESS;
}

int ActivationContextFile::status()
{
   HRESULT hr = licenseStatus();
   if (hr != LF_OK)
   {
      // most license file issues go through this codepath; output the error 
      // and the location of the file we saw it in
      core::activation::LicenseError error = getLicenseError(hr);
      std::stringstream msg;
      msg << licenseFile_.getAbsolutePath() << ": " << error.message;
      reportFailed("status", error.licError, msg.str());
      return EXIT_FAILURE;
   }
   else
   {
      // license file is OK (note that reportStatus validates
      // expiration for us)
      return reportStatus();
   }
}

int ActivationContextFile::deactivate()
{
   std::stringstream msg;
   msg << "The 'deactivate' command cannot be used with a license file "
          "(no deactivation is necessary). If you wish to deactivate a "
          "license key, remove the license file at " <<
          licenseFile_.getAbsolutePath() << " first.";
   reportFailed("deactivate", core::activation::LicError::FAIL, msg.str());
   return EXIT_SUCCESS;
}

int ActivationContextFile::activate()
{
   std::stringstream msg;
   msg << "The 'activate' command cannot be used because a license file "
          "is present. If you wish to activate using a license "
          "key instead of a file, remove the license file at " <<
          licenseFile_.getAbsolutePath() << " first.";
   reportFailed("activate", core::activation::LicError::ALREADY_ACTIVATED, msg.str());
   return EXIT_FAILURE;
}

int ActivationContextFile::verify()
{
   HRESULT status = licenseStatus();
   json::Object statusJson;
   if (status == LF_OK)
   {
      LicenseType type = pLicenseData_->licenseType();
      if (type == LicenseType::LicenseTypeFull)
      {
         statusJson = buildActivatedStatus();
      }
      else if (type == LicenseType::LicenseTypeTrial)
      {
         statusJson = buildEvaluationStatus();
      }
   }
   else
   {
      // see if we have a product key
      std::string licensee;
      if (pLicenseData_)
      {
         licensee = pLicenseData_->licensee();
      }
      statusJson["status"] = "expired";
      statusJson["has-key"] = hasProductKey();
      statusJson["has-trial"] = false;
      statusJson["licensee"] = licensee;
      if (licenseFile_.exists())
      {
         statusJson["license-file"] = licenseFile_.getAbsolutePath();
      }
   }

   // add timestamp
   statusJson["ts"] = date_time::millisecondsSinceEpoch();

   // serialize the json into a message
   return result().emitSignedJson(statusJson) ? EXIT_SUCCESS : EXIT_FAILURE;
}

int ActivationContextFile::acquireLease(bool /*verbose*/)
{
   // "acquire a lease" from the license file; this mimics the behavior of a
   // license server so that it is isn't necessary to change license modes if
   // you have a license file
   json::Object statusJson = buildActivatedStatus();
   statusJson["ts"] = date_time::millisecondsSinceEpoch();
   result().emitSignedJson(statusJson);

   // run an IO service forever (acquire-lease doesn't return)
   boost::asio::io_service service;
   boost::asio::io_service::work work(service);
   service.run();
   return EXIT_SUCCESS;
}

int ActivationContextFile::activateFile(const std::string& path)
{
   // ensure the given file exists
   FilePath licenseFile(path);
   if (!licenseFile.exists())
   {
      std::stringstream msg;
      msg << "The specified license file " << path << " does not exist.";
      reportFailed("activate", core::activation::LicError::OPEN, msg.str());
      return EXIT_FAILURE;
   }

   // load licensing data from the file to be sure it's valid (installing an
   // invalid license puts us in a bad spot!)
   boost::shared_ptr<LicenseFile> pLicenseFile;
   HRESULT hr = LicenseFile::loadLicenseFile(licenseFile, &pLicenseFile);
   if (hr == LF_OK)
   {
      pLicenseData_ = pLicenseFile;
   }
   else
   {
      reportFailed("reading license file", hr);
      return EXIT_FAILURE;
   }

   hr = pLicenseData_->isGenuine();
   if (hr != LF_OK)
   {
      reportFailed("validating license file", hr);
      return EXIT_FAILURE;
   }

   // make sure we don't try to activate a file that's already activated
   if (licenseFile.isEquivalentTo(licenseFile_))
   {
      reportFailed("moving license file", LF_E_ACTIVATED);
      return EXIT_FAILURE;
   }

   // did we find an existing file? if so, remove it first
   FilePath licenseDir;
   if (licenseFile_.exists())
   {
      licenseDir = licenseFile_.getParent();
      Error error = licenseFile_.remove();
      if (error)
      {
         std::stringstream msg;
         msg << "The existing license file " << licenseFile_.getAbsolutePath()
             << " could not be removed. Remove it manually and try again.";
         reportFailed("removing file", core::activation::LicError::FAIL, msg.str());
         return EXIT_FAILURE;
      }
   }

   // when replacing a license file, we default to whatever directory the old
   // file existed in, but if we don't have a directory in which to store the
   // license file yet, select the appropriate directory based on whether or
   // not we're operating in user space
   if (!licenseDir.exists())
   {
      if (options().userspace())
      {
         licenseDir = core::system::userSettingsPath(
                            core::system::userHomePath("R_USER|HOME"),
                            LICENSE_MANAGER_USER_VERIFY_CONFIG);
      }
      else
      {
         licenseDir = FilePath(LICENSE_MANAGER_VERIFY_CONFIG).getParent();
      }
   }

   if (!licenseDir.exists())
   {
      std::stringstream msg;
      msg << "The license file couldn't be placed in the directory "
          << licenseDir << " because it doesn't exist. Create the "
          << "directory and try again.";
      reportFailed("placing file", core::activation::LicError::FAIL, msg.str());
      return EXIT_FAILURE;
   }

   // form the destination path and perform the copy
   FilePath destFile = licenseDir.completePath(licenseFile.getStem() +
         LICENSE_FILE_EXT);
   Error error = licenseFile.copy(destFile);
   if (error)
   {
      std::stringstream msg;
      msg << "Could not install the license file to "
          << destFile.getAbsolutePath() << "; ensure that the permissions "
          << "are correct.";
      reportFailed("install license file", core::activation::LicError::FAIL, msg.str());
      return EXIT_FAILURE;
   }

#ifndef _WIN32
   // on posix platforms, attempt to set file permissions; this may not be
   // necessary depending on configuration, so don't fail hard if we can't
   error = core::system::changeFileMode(
            destFile, core::system::UserReadWriteGroupEveryoneReadMode);
   if (error) 
   {
      std::stringstream msg;
      msg << "Warning: could not make the installed license file "
          << destFile.getAbsolutePath() << " readable by everyone; "
          << "privilege may be required to read it.";
      reportError("activate file", core::activation::LicError::PERMISSION, msg.str());
   }
#endif

   // remember new location and report the status with the new license
   licenseFile_ = destFile;
   return reportStatus();
}

int ActivationContextFile::dispatchCommand(const std::string& command, 
                                           const std::string& argument)
{
   if (command == "status")
   {
      return status();
   }
   else if (command == "verify")
   {
      return verify();
   }
   else if (command == "acquire-lease" || command == "acquire-lease-verbose")
   {
      return acquireLease(command == "acquire-lease-verbose");
   }
   else if (command == "activate-file")
   {
      if (verifyArgumentProvided("license file", command, argument))
      {
         return activateFile(argument);
      }
      else
      {
         return EXIT_FAILURE;
      }
   }
   else if (command == "deactivate")
   {
      return deactivate();
   }
   else if (command == "activate")
   {
      return activate();
   }
   else if (command == "status-offline")
   {
      return status();
   }
   else if (command == "status-remote")
   {
      return status();
   }
   return EXIT_SUCCESS;
}

HRESULT ActivationContextFile::pdetsFromPath(const char* /*path*/)
{
   // no product details file needed for license files
   return LF_OK;
}

void ActivationContextFile::setProxy(const std::string& proxy)
{
   // no proxy needed for license files
}

core::activation::LicenseError ActivationContextFile::getLicenseError(HRESULT status) const
{
   // return an appropriate error message for the given error; they're somewhat
   // vague as a light defense against forgery
   switch(status)
   {
      case LF_E_OPEN:
         return core::activation::LicenseError(core::activation::LicError::OPEN,
                "The license file could not be opened. Please ensure that its permissions "
                "are correct.");

      case LF_E_PARSE:
         return core::activation::LicenseError(core::activation::LicError::PARSE,
                "The contents of the license file could not be parsed. Please obtain an "
                "up to date license file from RStudio.");

      case LF_E_EXPIRED:
         return core::activation::LicenseError(core::activation::LicError::EXPIRED,
                "The license has expired. Please obtain a new license file from RStudio Customer "
                "Support.");

      case LF_E_PRODUCT:
         return core::activation::LicenseError(core::activation::LicError::PRODUCT,
                "The license file does not apply to this RStudio product.");

      case LF_E_FIELDS:
         return core::activation::LicenseError(core::activation::LicError::FIELDS,
                "The license file does not contain the correct fields.");

      case LF_E_DATES:
         return core::activation::LicenseError(core::activation::LicError::DATES,
                "The license file does not specify valid dates.");

      case LF_E_NOT_LICENSE:
         return core::activation::LicenseError(core::activation::LicError::NOT_LICENSE,
                "The file specified does not appear to be an RStudio license file.");

      case LF_E_HMAC:
           return core::activation::LicenseError(core::activation::LicError::HMAC,
                "An error occurred while validating the license file.");

      case LF_E_SIGNATURE:
           return core::activation::LicenseError(core::activation::LicError::SIGNATURE,
                 "The license file is invalid.");

      case LF_E_DECODE:
           return core::activation::LicenseError(core::activation::LicError::DECODE,
                 "The content in the license file is not in the correct format.");

      case LF_E_DECRYPT:
           return core::activation::LicenseError(core::activation::LicError::DECRYPT,
                 "The license data could not be read.");

      case LF_E_LENGTH:
           return core::activation::LicenseError(core::activation::LicError::LENGTH,
                 "The license file is missing information.");

      case LF_E_LICENSE_TYPE:
           return core::activation::LicenseError(core::activation::LicError::LICENSE_TYPE,
                 "This type of license file is not supported.");

      case LF_E_ACTIVATED:
           return core::activation::LicenseError(core::activation::LicError::ACTIVATED,
                 "This license file is already activated.");

      default:
           return core::activation::LicenseError(core::activation::LicError::FAIL, "Licensing operation failed.");

   }
   return core::activation::LicenseError(core::activation::LicError::FAIL, "Unknown error.");
}

HRESULT ActivationContextFile::trialDays(uint32_t* pDaysRemaining)
{
   if (pDaysRemaining != nullptr)
      *pDaysRemaining = computeDaysLeft();
   return LF_OK;
}

std::string ActivationContextFile::trialType()
{
   return "File";
}

bool ActivationContextFile::hasTrial()
{
   return pLicenseData_ && 
          pLicenseData_->licenseType() == LicenseType::LicenseTypeTrial;
}

double ActivationContextFile::expirationTime()
{
   if (pLicenseData_)
   {
      return date_time::millisecondsSinceEpoch(pLicenseData_->expirationDate());
   }
   return 0;
}

bool ActivationContextFile::hasProductKey()
{
   return pLicenseData_ &&
          pLicenseData_->licenseType() == LicenseType::LicenseTypeFull;
}

std::string ActivationContextFile::licenseEngineVersion()
{
   // License files don't use LimeLM, so return an internal version. 
   return std::string("1.0.0.0");
}

} // namespace rstudio
} // namespace activation
