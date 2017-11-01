/*
 * LicenseFile.cpp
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
#include "LicenseFile.hpp"

#include <core/DateTime.hpp>
#include <core/FileSerializer.hpp>
#include <core/json/Json.hpp>
#include <core/json/JsonRpc.hpp>
#include <core/SafeConvert.hpp>
#include <core/system/System.hpp>

#include "limelm-config.h"

using namespace rstudio::core;

namespace rstudio {
namespace activation {

HRESULT LicenseFile::loadLicenseFile(const FilePath& file)
{
   // read the licensing data from the file
   std::string fileContents;
   Error error = readStringFromFile(file, &fileContents);
   if (error)
   {
      return LF_E_OPEN;
   }

   // attempt to parse as JSON, and bail if unsuccessful or we didn't get an object back
   json::Value licenseData;
   if (!json::parse(fileContents, &licenseData))
   {
      return LF_E_PARSE;
   }
   if (licenseData.type() != json::ObjectType)
   {
      return LF_E_PARSE;
   }

   // intermediate objects
   std::string issueDate, expirationDate;
   json::Object features;

   // read all the license fields
   error = json::readObject(licenseData.get_obj(),
         "product_name",    &productName_, 
         "product_guid",    &productGuid_,
         "issue_code",      &issueCode_,
         "product_key",     &productKey_,
         "features",        &features,
         "issue_date",      &issueDate,
         "expiration_date", &expirationDate,
         "licensee",        &licensee_);

   if (error)
   {
      return LF_E_FIELDS;
   }

   // parse the issue date and expiration date fields
   if (!date_time::parseUtcTimeFromIsoString(issueDate, &issueDate_) ||
       !date_time::parseUtcTimeFromIsoString(expirationDate, &expirationDate_))
   {
      return LF_E_DATES; 
   }

   // read each feature
   for (json::Object::const_iterator it = features.begin(); it != features.end(); ++it)
   {
      if (it->second.type() == json::StringType)
      {
         features_[it->first] = it->second.get_str();
      }
      else if (it->second.type() == json::IntegerType)
      {
         features[it->first] = safe_convert::numberToString(it->second.get_int());
      }
      else
      {
         // other types are currently ignored
      }
   }

   return LF_OK;
}

HRESULT LicenseFile::isGenuine()
{
   // check product code
   if (productGuid() != LIMELM_VERSION_GUID)
   {
      return LF_E_PRODUCT;
   }
   
   // check expiration date
   if (date_time::millisecondsSinceEpoch() > 
       date_time::millisecondsSinceEpoch(expirationDate()))
   {
      return LF_E_EXPIRED;
   }

   return LF_OK;
}

std::string LicenseFile::productName()
{
   return productName_;
}

std::string LicenseFile::productGuid()
{
   return productGuid_;
}

std::string LicenseFile::issueCode()
{
   return issueCode_;
}

std::string LicenseFile::productKey()
{
   return productKey_;
}

std::string LicenseFile::featureValue(const std::string& feature)
{
   std::map<std::string, std::string>::iterator it = features_.find(feature);
   if (it == features_.end())
   {
      // for symmetry with LimeLM, we just return an empty string when asked for a feature that
      // isn't defined
      return std::string();
   }
   return it->second;
}

boost::posix_time::ptime LicenseFile::issueDate()
{
   return issueDate_;
}

boost::posix_time::ptime LicenseFile::expirationDate()
{
   return expirationDate_;
}

std::string LicenseFile::licensee()
{
   return licensee_;
}

} // namespace rstudio
} // namespace activation

