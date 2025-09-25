/*
 * ConfigTypesErrors.cpp
 *
 * Copyright (C) 2025 by Posit Software, PBC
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

#include "ConfigTypesErrors.hpp"

namespace rstudio::server::admin_ui {

const boost::system::error_category& configTypesCategory()
{
   static ConfigTypesErrorCategory instance;
   return instance;
}

const char* ConfigTypesErrorCategory::name() const noexcept
{
   return "ConfigTypesErrorCategory";
}

std::string ConfigTypesErrorCategory::message(int ev) const
{
   switch (static_cast<errc::errc_t>(ev))
   {
      case errc::JsonNotObject:
         return "JSON string for section is not an object";
      case errc::SectionsNotArray:
         return "Sections member is not an array";
      case errc::SectionNotObject:
         return "Section is not a JSON object";
      case errc::SectionMissingKey:
         return "Section is missing key attribute";
      case errc::SectionKeyNotString:
         return "Section key attribute is not a string";
      case errc::FieldsNotArray:
         return "Fields member is not an array";
      case errc::FieldNotObject:
         return "Field is not a JSON object";
      case errc::FieldMissingKey:
         return "Field is missing key attribute";
      case errc::FieldKeyNotString:
         return "Field key attribute is not a string";
      case errc::FieldMemberTypeMismatch:
         return "Field member type does not match expected type";
      case errc::ErrorsNotArray:
         return "Errors member is not an array";
      default:
         return "Unknown error type";
   }
}

core::Error configError(errc::errc_t in_errc,
                        const core::ErrorLocation& loc,
                        const std::string& message)
{
   auto error = core::Error(in_errc, loc);
   if (!message.empty())
      error.addProperty("message", message);
   return error;
}

} // namespace rstudio::server::admin_ui
