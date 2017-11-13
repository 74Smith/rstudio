/*
 * LicenseFileKey.cpp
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
#include "LicenseFileKey.hpp"

#include <core/json/JsonRpc.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace activation {

std::string LicenseFileKey::signatureText()
{
   return productGuid() + productKey() + licensee() + 
          featureValue("expiration") + issueCode();
}

LicenseType LicenseFileKey::licenseType()
{
   return LicenseTypeFull;
}

HRESULT LicenseFileKey::loadLicenseData(const json::Object& data)
{
   // read shared licensing data
   HRESULT hr = LicenseFile::loadLicenseData(data);
   if (hr != LF_OK)
   {
      return hr;
   }

   // read the top-level licensing fields
   json::Array fields;
   Error error = json::readObject(data,
         "fields",         &fields, 
         "product_key",    &productKey_,
         "created_date",   &createdDate_,
         "customer_email", &customerEmail_);
   if (error)
   {
      return LF_E_FIELDS;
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

std::string LicenseFileKey::featureValue(const std::string& feature)
{
   // check LimeLM features
   std::map<std::string, std::string>::iterator it = fields_.find(feature);
   if (it == fields_.end())
   {
      // for symmetry with LimeLM, we just return an empty string when asked for a feature that
      // isn't defined
      return std::string();
   }
   return it->second;
}

std::string LicenseFileKey::productKey()
{
   return productKey_;
}

} // namespace rstudio
} // namespace activation
