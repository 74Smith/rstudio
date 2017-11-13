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
#include "LicenseFileKey.hpp"
#include "LicenseFileTrial.hpp"

#include <boost/algorithm/string/replace.hpp>
#include <boost/make_shared.hpp>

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

HRESULT LicenseFile::loadLicenseFile(const FilePath& file, 
      boost::shared_ptr<LicenseFile>* pFile)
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

   // clean up newlines
   boost::replace_all(fileContents, "\n", "");

   // decrypt base64 
   std::vector<unsigned char> decoded;
   error = core::system::crypto::base64Decode(fileContents, &decoded);
   if (error)
   {
      return LF_E_DECODE;
   }

   // ensure we have a reasonable-looking number of bytes left
   if (decoded.size() < 128) 
   {
      return LF_E_LENGTH;
   }

   // use pre-shared AES decryption key to perform the decryption
   unsigned char k[] = { 250, 247, 91, 191, 29,  76, 217, 184, 
                          22, 112, 30, 173, 229, 229, 81, 209 };
   std::vector<unsigned char> kv(k, k+16);

   // extract initialization vector from first 16 bytes
   std::vector<unsigned char> iv(decoded.begin(), decoded.begin() + 16);

   // perform the decryption using remaining bytes
   std::vector<unsigned char> decrypted;
   decoded.erase(decoded.begin(), decoded.begin() + 16);
   error = core::system::crypto::aesDecrypt(decoded, kv, iv, &decrypted);
   if (error)
   {
      return LF_E_DECRYPT;
   }

   // attempt to parse as JSON, and bail if unsuccessful or we didn't get an object back
   std::string licenseText(decrypted.begin(), decrypted.end());
   json::Value licenseData;
   if (!json::parse(licenseText, &licenseData))
   {
      return LF_E_PARSE;
   }
   if (licenseData.type() != json::ObjectType)
   {
      return LF_E_PARSE;
   }

   // figure out what kind of license we're dealing with
   std::string licenseType;
   error = json::readObject(licenseData.get_obj(), "type", &licenseType);
   if (error) 
   {
      return LF_E_FIELDS;
   }

   if (licenseType == LICENSE_TYPE_KEY)
   {
      *pFile = boost::make_shared<LicenseFileKey>();
   }
   else if (licenseType == LICENSE_TYPE_TRIAL)
   {
      *pFile = boost::make_shared<LicenseFileTrial>();
   }
   else
   {
      return LF_E_LICENSE_TYPE;
   }

   return (*pFile)->loadLicenseData(licenseData.get_obj());
}

HRESULT LicenseFile::loadLicenseData(const json::Object& data)
{
   // intermediate objects
   json::Object licenseContents;
   std::string issueDate;
   std::string signature;

   // extract the shared license object
   Error error = json::readObject(data, 
         "license",   &licenseContents,
         "signature", &signature_);
   if (error)
   {
      return LF_E_FIELDS;
   }

   // read the top-level licensing fields
   error = json::readObject(licenseContents,
         "product_name",    &productName_, 
         "product_guid",    &productGuid_,
         "issue_code",      &issueCode_,
         "issue_date",      &issueDate,
         "expiration_date", &expirationString_,
         "licensee",        &licensee_);
   if (error)
   {
      return LF_E_FIELDS;
   }

   // parse the issue date and expiration date
   if (!date_time::parseUtcTimeFromIsoString(issueDate, &issueDate_) ||
       !date_time::parseUtcTimeFromIsoString(expirationString_, &expirationDate_))
   {
      return LF_E_DATES; 
   }

   return LF_OK;
}

std::string LicenseFile::expirationString()
{
   // the text of the expiration date is preserved for use in the HMAC signature
   return expirationString_;
}

boost::posix_time::ptime LicenseFile::expirationDate()
{
   return expirationDate_;
}

HRESULT LicenseFile::isGenuine()
{
   // check product code
   if (productGuid() != LIMELM_VERSION_GUID)
   {
      return LF_E_PRODUCT;
   }

   // check internal signature
   unsigned char k[] = { 18, 112, 186, 57,  219,  27, 62, 237, 
                         99, 229, 254, 164, 206, 169, 43 };
   std::vector<unsigned char> kv(k, k+15);
   std::vector<unsigned char> s;
   Error error = core::system::crypto::HMAC_SHA2(signatureText(), kv, &s);
   if (error) 
   {
      return LF_E_HMAC;
   }
   std::string signature;
   core::system::crypto::base64Encode(&s[0], s.size(), &signature);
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

std::string LicenseFile::feature(const std::string& feature)
{
   // special treatment for built-in/non LimeLM fields
   if (feature == "licensee")
   {
      return licensee();
   }
   else if (feature == "issue-code")
   {
      return issueCode();
   }
   else
   {
      return featureValue(feature);
   }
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

