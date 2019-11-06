
/*
* SlurmError.cpp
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

#include "SlurmError.hpp"

#include <cassert>

#include <boost/regex.hpp>

#include <shared_core/Error.hpp>

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace slurm {
namespace errc {

core::Error toSlurmError(const std::string& errorMessage, const core::ErrorLocation& errorLocation)
{
   static const boost::regex reqNodeConfigExpr("Requested node configuration is not available");

   if (boost::regex_search(errorMessage, reqNodeConfigExpr))
      return core::Error(errc::InvalidRequest, errorLocation);

   if (!errorMessage.empty())
      return core::Error(errc::UnknownError,
                         slurmErrorCategory().message(errc::UnknownError) + ": " + errorMessage,
                         errorLocation);

   return core::Error(errc::UnknownError, errorLocation);
}

} // namespace errc

class SlurmErrorCategory : public boost::system::error_category
{
public:
   virtual const char* name() const BOOST_NOEXCEPT
   {
      return "slurm";
   }

   virtual std::string message(int ev) const
   {
      switch (ev)
      {
         case errc::Success:
            return "Success";

         case errc::ParseError:
            return "Failed to parse response from Slurm command";

         case errc::JobNotFound:
            return "Requested job could not be found";

         case errc::InvalidResponse:
            return "An invalid response was received from Slurm";

         case errc::InvalidRequest:
            return "An invalid request was received from the user";

         case errc::Truncation:
            return "Slurm response was truncated";

         case errc::UnknownError:
            return "Slurm command exited due to an unknown error";
      }

      assert(false);
      return "";
   }
};

const boost::system::error_category& slurmErrorCategory()
{
   static const SlurmErrorCategory slurmErrorCategoryConst;
   return slurmErrorCategoryConst;
}


} // namespace slurm
} // namespace impls
} // namespace job_launcher
} // namespace rstudio