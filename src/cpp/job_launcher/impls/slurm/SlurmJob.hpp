/*
* SlurmJob.hpp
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

#ifndef RSTUDIO_CPP_SLURMJOB_HPP
#define RSTUDIO_CPP_SLURMJOB_HPP

#include <string>
#include <vector>

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace slurm {

struct SlurmJob
{
   std::string stdIn;
   std::vector<std::string> sbatchArgs;
};

} // namespace slurm
} // namespace impls
} // namespace job_launcher
} // namespace rstudio

#endif
