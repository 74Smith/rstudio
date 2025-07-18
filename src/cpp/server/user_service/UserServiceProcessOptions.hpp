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
#include <core/Result.hpp>

#include <shared_core/Error.hpp>

namespace rstudio {
namespace server {
namespace user_service {

static constexpr const char* kUserServiceSocketPathEnvVar =
    "WORKBENCH_USER_SERVICE_SOCKET_PATH";
static constexpr const char* kUserServiceHomeDirRootEnvVar =
    "WORKBENCH_USER_SERVICE_HOME_DIR_ROOT";
static constexpr const char* kMkHomeDirEnvVar = "WORKBENCH_MKHOMEDIR";
static constexpr const char* kNamedUserLimitEnvVar = "WORKBENCH_NAMED_USER_LIMIT";
static constexpr const char* kStartUidEnvVar = "WORKBENCH_MIN_USER_ID";
static constexpr const char* kStartGidEnvVar = "WORKBENCH_MIN_GROUP_ID";
static constexpr const char* kUserServiceEnableProfilingEnvVar =
    "USER_SERVICE_ENABLE_PROFILING";
static constexpr const char* kUserServiceRequestKeyEnvVar =
    "WORKBENCH_USER_SERVICE_REQUEST_KEY";
static constexpr const char* kUserServiceNssRootTokenEnvVar =
    "WORKBENCH_USER_SERVICE_NSS_ROOT_TOKEN";
static constexpr const char* kUserServiceNssUserTokenEnvVar =
    "WORKBENCH_USER_SERVICE_NSS_USER_TOKEN";
static constexpr const char* kUserServiceSocket = "user-service.socket";

static const int minStartUid = 1000;
static const int minStartGid = 1000;

core::Result<std::string> userServiceRequestKey();

class UserServiceProcessOptions
{
 public:
   core::Error configure(const core::database::ConnectionOptions& databaseOptions,
             core::Result<std::string> nssUserToken,
             core::Result<std::string> nssRootToken);
   const core::system::Options& environment() const;
   const std::vector<std::string>& args() const;
   const std::string& postgresPassword() const;

 private:
   core::system::Options environment_;
   std::vector<std::string> args_;
   std::string postgresPassword_{""};
};

} // namespace user_service
} // namespace server
} // namespace rstudio
