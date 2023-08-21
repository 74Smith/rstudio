/*
 * UserServiceProcessOptions.hpp
 *
 * Copyright (C) 2023 by Posit Software, PBC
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

#include <core/Database.hpp>
#include <core/system/Types.hpp>

#include <shared_core/Error.hpp>

namespace rstudio {
namespace server {
namespace user_service {

static constexpr const char* kUserServiceSocketPathEnvVar =
    "WORKBENCH_USER_SERVICE_SOCKET_PATH";
static constexpr const char* kUserServiceDbPasswordEnvVar =
    "WORKBENCH_USER_SERVICE_DB_PASS";
static constexpr const char* kUserServiceDbUriEnvVar =
    "WORKBENCH_USER_SERVICE_DB_URI";
static constexpr const char* kUserServiceHomeDirRootEnvVar =
    "WORKBENCH_USER_SERVICE_HOME_DIR_ROOT";
static constexpr const char* kUserServiceSocket = "user-service.socket";

class UserServiceProcessOptions
{
 public:
   core::Error configure(const core::database::ConnectionOptions& databaseOptions);
   const core::system::Options& environment() const;
   const std::vector<std::string>& args() const;

 private:
   core::system::Options environment_;
   std::vector<std::string> args_;
};

} // namespace user_service
} // namespace server
} // namespace rstudio
