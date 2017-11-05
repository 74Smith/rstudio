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
#include <core/system/Crypto.hpp>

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
   std::string issueDate;
   json::Array fields;

   // read all the license fields
   error = json::readObject(licenseData.get_obj(),
         "product_name",    &productName_, 
         "product_guid",    &productGuid_,
         "issue_code",      &issueCode_,
         "product_key",     &productKey_,
         "fields",          &fields,
         "issue_date",      &issueDate,
         "licensee",        &licensee_,
         "signature",       &signature_);

   if (error)
   {
      return LF_E_FIELDS;
   }

   // parse the issue date
   if (!date_time::parseUtcTimeFromIsoString(issueDate, &issueDate_))
   {
      return LF_E_DATES; 
   }

   // read each feature field; ignore anything that doesn't look like a feature
   for (size_t i = 0; i < fields.size(); i++)
   {
      json::Value val = fields.at(i);
      if (val.type() != json::ObjectType)
         continue;
      std::string name, value;
      error = json::readObject(val.get_obj(), 
         "name",  &name,
         "value", &value);
      if (error)
         continue;

      fields_[name] = value;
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

   // check internal signature
   std::string message(productGuid() + productKey() + licensee() + 
         featureValue("expiration") + issueCode());
   unsigned char k[] = { 18, 112, 186, 57,  219,  27, 62, 237, 
                         99, 229, 254, 164, 206, 169, 43 };
   std::vector<unsigned char> kv(k, k+15);
   std::vector<unsigned char> s;
   Error error = core::system::crypto::HMAC_SHA2(message, kv, &s);
   if (error) 
   {
      return LF_E_HMAC;
   }
   std::string signature;
   core::system::crypto::base64Encode(&s[0], s.size(), &signature);
   std::cerr << "sig " << signature << " expected " << signature_ << std::endl;
   if (signature != signature_)
   {
      return LF_E_SIGNATURE;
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

