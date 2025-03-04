/*
 * OutputFileStorage.hpp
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

#ifndef OUTPUT_FILE_STORAGE
#define OUTPUT_FILE_STORAGE

#include "IOutputStorage.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace audited_jobs {

class OutputFileStorage : public IOutputStorage
{
 public:
   /**
    * @brief Constructs an OutputFileStorage object.
    * 
    * @param owner A string representing a valid POSIX username to be used as
    *              the owner of the output files. Defaults to "rstudio-server".
    */
   OutputFileStorage(std::string owner = "rstudio-server");

   /**
    * @brief Retrieves the output identified by name from the provided uri.
    *
    * @param jobId The unique identifier of the job.
    * @param name The name associated with the job output, in this case the filename.
    * @param uri The URI where the job output is stored, in this cast the filepath string.
    * @return A Result object containing the job output as a string, or an error.
    */
   virtual core::Result<std::string> getJobOutput(const std::string& jobId,
                                                  const std::string name,
                                                  const std::string uri) const override;

   
   /**
    * @brief Stores the output of a job to a file named name at the specified uri.
    * 
    * @param jobId The unique identifier of the job.
    * @param name The name of the job output, in this case the filename.
    * @param uri The URI where the job output is stored, in this case a filepath string.
    * @param output The actual output data of the job.
    * @return core::Error indicating success or failure of the operation.
    */
   virtual core::Error storeJobOutput(const std::string& jobId,
                                      const std::string& name,
                                      const std::string& uri,
                                      const std::string& output) const override;
   
 private:
   std::string owner_;
};

} // namespace audited_jobs
} // namespace server
} // namespace rstudio

#endif
