/*
 * ValidationErrors.hpp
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

#ifndef VALIDATION_ERRORS_HPP
#define VALIDATION_ERRORS_HPP

/*
 * The types defined here come from the Admin UI Go code. If changes there, they
 * should be updated here as well. See
 * src/go/admin_ui/values/validation_errors/validation_errors.go
 *
 * Note that the "Launcher" errors are not mirrored here, as they are not used
 * or returned by the Admin Config API.
 */

#include <boost/system/error_code.hpp>
#include <core/Result.hpp>
#include <shared_core/Error.hpp>
#include <shared_core/json/Json.hpp>

namespace rstudio::server::admin_ui::validation {

enum class ValidationErrorLevel
{
   Error,
   Warning,
   Info
};

struct ValidationError
{
   ValidationErrorLevel level;
   core::Error error;
};

class ValidationErrorsCategory : public boost::system::error_category
{
 public:
   const char* name() const noexcept override;
   std::string message(int ev) const override;
};

const boost::system::error_category& validationErrorsCategory();

namespace errc {
enum errc_t
{
   Any = 1,
   VersionMismatch,
   Constraint,
   UnrecognizedKey,
   DuplicateKey,
   InvalidType,
   InvalidKey,
};
} // namespace errc
} // namespace rstudio::server::admin_ui::validation

namespace RSTUDIO_BOOST_NAMESPACE {
namespace system {
template <> struct is_error_code_enum<rstudio::server::admin_ui::validation::errc::errc_t>
{
   static const bool value = true;
};
} // namespace system
} // namespace RSTUDIO_BOOST_NAMESPACE

namespace rstudio::server::admin_ui::validation {
core::Result<ValidationError>
parseValidationError(const core::ErrorLocation& loc, core::json::Value& val);

void logValidationError(const ValidationError& validationError, const std::string& context = "");

namespace errc {

inline boost::system::error_code make_error_code(errc_t e)
{
   return boost::system::error_code(e, validationErrorsCategory());
}

inline boost::system::error_condition make_error_condition(errc_t e)
{
   return boost::system::error_condition(e, validationErrorsCategory());
}

} // namespace errc
} // namespace rstudio::server::admin_ui

#endif // VALIDATION_ERRORS_HPP
