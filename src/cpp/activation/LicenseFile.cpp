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

#include "LicenseFile.hpp"

#include <core/json/Json.hpp>
#include <core/json/JsonRpc.hpp>
#include <core/FileSerializer.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace activation {

HRESULT LicenseFile::loadLicenseFile(const FilePath& file)
{
   // read the licensing data from the file
   std::string fileContents;
   Error error = readStringFromFile(file, &contents);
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

   // read all the license fields
   json::Object features;
   error = json::readObject(licenseData.get_obj(),
         "product-name",    &productName_, 
         "product-guid",    &productGuid_,
         "issue-code",      &issueCode_,
         "product-key",     &productKey_,
         "features",        &features,
         "issue-date",      &issueDate_,
         "expiration-date", &expirationDate_,
         "licensee",        &licensee_);

   // read each feature
   for (json::Object::const_iterator it = features.begin(); it != features.end(); ++it)
   {
      if (it->second.type() == json::StringType)
      {
         features_[it->first] = it->second.get_str();
      }
      else if (it->second.type() == json::IntegerType)
      {
         features[it->fist] = safe_convert::numberToString(it->second.get_int());
      }
      else
      {
         // other types are currently ignored
      }
   }
}


} // namespace rstudio
} // namespace activation

