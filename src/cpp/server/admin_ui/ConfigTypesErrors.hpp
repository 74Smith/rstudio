/*
 * ConfigTypesErrors.hpp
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

#ifndef CONFIG_TYPES_ERRORS_HPP
#define CONFIG_TYPES_ERRORS_HPP

#include <boost/system/error_code.hpp>
#include <shared_core/Error.hpp>

namespace rstudio::server::admin_ui {

class ConfigTypesErrorCategory : public boost::system::error_category
{
 public:
   const char* name() const noexcept override;
   std::string message(int ev) const override;
};

const boost::system::error_category& configTypesCategory();

namespace errc {
enum errc_t
{
   JsonNotObject = 1,
   SectionsNotArray,
   SectionNotObject,
   SectionMissingKey,
   SectionKeyNotString,
   FieldsNotArray,
   FieldNotObject,
   FieldMissingKey,
   FieldMissingValue,
   FieldKeyNotString,
   FieldMemberTypeMismatch,
   ErrorsNotArray,
};
} // namespace errc
} // namespace rstudio::server::admin_ui

namespace RSTUDIO_BOOST_NAMESPACE {
namespace system {
template <> struct is_error_code_enum<rstudio::server::admin_ui::errc::errc_t>
{
   static const bool value = true;
};
} // namespace system
} // namespace RSTUDIO_BOOST_NAMESPACE

namespace rstudio::server::admin_ui {

core::Error configError(errc::errc_t in_errc,
                        const core::ErrorLocation& loc,
                        const std::string& message = "");

namespace errc {

inline boost::system::error_code make_error_code(errc_t e)
{
   return boost::system::error_code(e, configTypesCategory());
}

inline boost::system::error_condition make_error_condition(errc_t e)
{
   return boost::system::error_condition(e, configTypesCategory());
}

} // namespace errc
} // namespace rstudio::server::admin_ui

#endif // CONFIG_TYPES_ERRORS_HPP
