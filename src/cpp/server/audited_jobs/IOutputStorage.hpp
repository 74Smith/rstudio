/*
 * IOutputStorage.hpp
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

#ifndef IOUTPUT_STORAGE
#define IOUTPUT_STORAGE

#include <string>

#include <core/Result.hpp>

#include <shared_core/Error.hpp>

namespace rstudio {
namespace server {
namespace audited_jobs {

class IOutputStorage
{
 public:
   virtual ~IOutputStorage() = default;

   /**
    * @brief Retrieves the output of a job from the specified URI.
    *
    * @param jobId The unique identifier of the job.
    * @param name The name of the output to retrieve.
    * @param uri The URI from which to retrieve the job output.
    * @return A Result object containing the job output as a string or an error.
    */
   virtual core::Result<std::string> getJobOutput(const std::string& jobId,
                                                  const std::string name,
                                                  const std::string uri) const = 0;

   /**
    * @brief Stores the output of a job.
    * 
    * @param jobId The unique identifier of the job.
    * @param name The name of the job output.
    * @param uri The URI where the job output is stored.
    * @param output The output data to be stored.
    * @return core::Error indicating the success or failure of the operation.
    */
   virtual core::Error storeJobOutput(const std::string& jobId,
                                      const std::string& name,
                                      const std::string& uri,
                                      const std::string& output) const = 0;
};

} // namespace audited_jobs
} // namespace server
} // namespace rstudio

#endif
