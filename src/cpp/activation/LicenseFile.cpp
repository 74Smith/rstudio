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
#include <core/StringUtils.hpp>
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

   // trim any leading/trailing space
   fileContents = string_utils::trimWhitespace(fileContents);

   // validate and remove the header
   std::string expectedHeader(LICENSE_HEADER);
   if (fileContents.substr(0, expectedHeader.length()) != expectedHeader)
   {
      return LF_E_NOT_LICENSE;
   }
   fileContents = fileContents.substr(expectedHeader.length());

   // the footer is optional, but if present we can ignore the rest of the file
   std::string expectedFooter(LICENSE_FOOTER);
   std::size_t footerPos = fileContents.find(expectedFooter);
   if (footerPos != std::string::npos)
   {
      fileContents = fileContents.substr(0, footerPos);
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
   json::Object fields;

   // read all the license fields
   error = json::readObject(licenseData.get_obj(),
         "product_name",    &productName_, 
         "product_guid",    &productGuid_,
         "issue_code",      &issueCode_,
         "product_key",     &productKey_,
         "fields",          &fields,
         "issue_date",      &issueDate,
         "licensee",        &licensee_);

   if (error)
   {
      return LF_E_FIELDS;
   }

   // parse the issue date and expiration date fields
   if (!date_time::parseUtcTimeFromIsoString(issueDate, &issueDate_))
   {
      return LF_E_DATES; 
   }

   // read each feature
   for (json::Object::const_iterator it = fields.begin(); it != fields.end(); ++it)
   {
      if (it->second.type() == json::StringType)
      {
         fields_[it->first] = it->second.get_str();
      }
      else if (it->second.type() == json::IntegerType)
      {
         fields[it->first] = safe_convert::numberToString(it->second.get_int());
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
   std::map<std::string, std::string>::iterator it = fields_.find(feature);
   if (it == fields_.end())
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

std::string LicenseFile::licensee()
{
   return licensee_;
}

} // namespace rstudio
} // namespace activation

