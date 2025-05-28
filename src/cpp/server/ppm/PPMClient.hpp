/*
 * PPMClient.hpp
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

#ifndef PPM_CLIENT_HPP
#define PPM_CLIENT_HPP

#include <string>
#include <vector>
#include <functional>

#include <boost/system/errc.hpp>

#include <core/Result.hpp>
#include <core/http/Request.hpp>
#include <core/http/Response.hpp>
#include <core/http/URL.hpp>

#include <shared_core/Error.hpp>

namespace rstudio {
namespace server {
namespace ppm {

/**
 * @brief Check if the PPM is enabled.
 * 
 * This function checks if the PPM (Package Manager) is enabled by checking
 * the configuration file. It returns true if PPM is enabled, false otherwise.
 * 
 * @return true if PPM is enabled, false otherwise.
 */
bool usingPPM();

/**
 * @brief Get a base64 encoded version of a repos.conf file derived from the PPM.
 * 
 * @return A string containing the PPM configuration.
 */
std::string getReposConf();

/**
 * @brief Initialize the PPM integration.
 * 
 * This function initializes the PPM integration by checking if the PPM is enabled 
 * and if the configuration file is valid. It returns an error if the PPM is not
 * enabled or if the configuration file is invalid.
 * 
 * @return An error object indicating the success or failure of the initialization.
 */
core::Error initialize();

// the below is exposed for testing
using SendRequestFunction = std::function<core::Error(core::http::Request&, core::http::Response*)>;

struct Repo 
{
   int id;
   std::string name;
   std::string url;
   std::string type;

   std::string toIniString() const 
   {
      return name + "=" + url  + "/latest";
   }
};

class PPMClient
{
public:
   PPMClient(SendRequestFunction sendRequest, rstudio::core::http::URL url);
   core::Result<std::vector<Repo>> listRepos() const;

   SendRequestFunction sendRequest_;
   rstudio::core::http::URL url_;
};

// Change return type from reference to value
core::Result<PPMClient> ppmClient(rstudio::core::http::URL ppmUrl);

} // namespace ppm
} // namespace server
} // namespace rstudio

#endif

