/*
* SlurmErrors.hpp
*
* Copyright (C) 2019 by RStudio, Inc.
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

#ifndef LAUNCHER_IMPLS_SLURM_SLURM_ERROR_HPP
#define LAUNCHER_IMPLS_SLRUM_SLURM_ERROR_HPP

#include <boost/system/error_code.hpp>

namespace rstudio {
namespace core {

class Error;
class ErrorLocation;

} // namespace core
} // namespace rstudio

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace slurm {
namespace errc {

enum errc_t
{
   Success = 0,
   ParseError = 1,      // The output from slurm could not be parsed.
   JobNotFound = 2,     // The job could not be found.
   InvalidResponse = 3, // Slurm returned an invalid response (e.g. mismatched Job ID)
   InvalidRequest = 4,  // The user submitted invalid parameters.
   Truncation = 5,      // All or part of the response was truncated.
   OutputFileNotFound = 6,
   UnknownError = 7
};

core::Error toSlurmError(const std::string& errorMessage, const core::ErrorLocation& errorLocation);

}
} // namespace slurm
} // namespace impls
} // namespace job_launcher
} // namespace rstudio

namespace RSTUDIO_BOOST_NAMESPACE {
namespace system {

template <>
struct is_error_code_enum<rstudio::job_launcher::impls::slurm::errc::errc_t>
{
   static const bool value = true;
};

} // namespace system
} // namespace boost

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace slurm {

const boost::system::error_category& slurmErrorCategory();

namespace errc {

inline boost::system::error_code make_error_code(errc_t e)
{
   return boost::system::error_code(e, slurmErrorCategory());
}

inline boost::system::error_condition make_error_condition(errc_t e)
{
   return boost::system::error_condition(e, slurmErrorCategory());
}

} // namespace errc

}
}
}
}

#endif
