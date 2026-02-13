/*
 * ServerJobLauncher.hpp
 *
 * Copyright (C) 2022 by RStudio, PBC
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

#ifndef SERVER_JOB_LAUNCHER_HPP
#define SERVER_JOB_LAUNCHER_HPP

#include <core/http/AsyncClient.hpp>
#include <core/http/AsyncConnection.hpp>
#include <core/r_util/RSessionLaunchProfile.hpp>
#include <shared_core/Error.hpp>

#include <core/json/JsonRpc.hpp>

#include "ServerJobLauncherParams.hpp"
#include "job_launcher/Job.hpp"
#include "job_launcher/LauncherClient.hpp"

typedef boost::function<void()> StaleEndpointHandler;

// Environment variables for identifying product type
static constexpr const char* kRstudioProductEnvVar = "RSTUDIO_PRODUCT";
static constexpr const char* kPositProductEnvVar = "POSIT_PRODUCT";
static constexpr const char* kProductName = "WORKBENCH";

// Jupyter and VS Code session environment variables
constexpr const char* kUriSchemeEnvVar = "RS_URI_SCHEME";
constexpr const char* kUvicornRootPathEnvVar = "UVICORN_ROOT_PATH";

// VS Code session environment variables
constexpr const char* kHomeUrlEnvVar = "RS_HOME_URL";
constexpr const char* kVSCodeUserExtensionConfigEnvVar = "RS_VSCODE_USER_EXT";

// Poistron session environment variables
constexpr const char* kPositronUserExtensionConfigEnvVar =
    "RS_POSITRON_USER_EXT";
constexpr const char* kPositronBaseUrlEnvVar = "WORKBENCH_WEB_BASE_URL";
constexpr const char* kPositronLicenseKeyEnvVar = "POSITRON_LICENSE_KEY";
constexpr const char* kVSCodeUserDataDirEnvVar = "RS_VSCODE_USER_DATA_DIR";

// VS Code environment variables that correspond to code-server variables
// These names must match the variables used by code-server exactly

// Code Server >= 4.0.0
constexpr const char* kCodeServerExtensionsGallaryEnvVar = "EXTENSIONS_GALLERY";

// Code Server < 4.0.0
constexpr const char* kCodeServerServiceUrlEnvVar = "SERVICE_URL";
constexpr const char* kCodeServerItemUrlEnvVar = "ITEM_URL";

namespace rstudio {
namespace server {
namespace job_launcher {

extern const char* kRSessionPortRegex;

// which type of job to apply launcher collections to
enum class JobTypeScope
{
   ANY,
   ADHOC,
   SESSION
};

// which type of workspace to apply launcher collections to
enum class WorkbenchScope
{
   ANY,
   RSTUDIO,
   JUPYTER_LAB,
   JUPYTER_NOTEBOOK,
   VS_CODE,
   POSITRON
};

// representation of a configured launcher mount
struct MountConfigEntry
{
   JobTypeScope jobScope;
   WorkbenchScope workbenchScope;
   std::string cluster;
   rstudio::job_launcher::impls::Mount mount;
   std::vector<std::string> groups;
};

// representation of a configured launcher environment
struct EnvironmentConfigEntry
{
   JobTypeScope jobScope;
   WorkbenchScope workbenchScope;
   std::string cluster;
   core::system::Options environment;
};

typedef std::vector<rstudio::job_launcher::impls::ExposedPort> ExposedPorts;

// representation of a configured launcher exposed ports collection
struct PortConfigEntry
{
   JobTypeScope jobScope;
   WorkbenchScope workbenchScope;
   std::string cluster;
   ExposedPorts ports;
};

struct SessionContainerInfo
{
   bool isContainerSession{false};
   bool useHostPorts{false};
   bool supportsInitContainers{false};
};

std::set<std::string> getConfiguredSessionContainerImages();
std::set<std::string> getConfiguredAdhocJobContainerImages();

std::vector<MountConfigEntry> getConfiguredMounts();

void getLauncherSessions(
    const std::string& username,
    const std::vector<std::string>& fields,
    const std::vector<std::string>& statuses,
    const boost::function<void(const core::json::Array&)>& onComplete,
    const core::http::ErrorHandler& onError);

core::Error submitJob(
    const std::string& username,
    rstudio::job_launcher::impls::JobPtr job,
    bool applyConfigSettings,
    const boost::shared_ptr<rstudio::job_launcher::client::LauncherClient>&
        client,
    const rstudio::job_launcher::client::GetJobCompletionHandler& onComplete,
    const core::http::ErrorHandler& onError);

core::Error submitJob(
    const std::string& username,
    rstudio::job_launcher::impls::JobPtr job,
    bool applyConfigSettings,
    const rstudio::job_launcher::client::GetJobCompletionHandler& onComplete,
    const core::http::ErrorHandler& onError);

core::Error launchSession(
    core::r_util::SessionLaunchProfile profile,
    const std::vector<std::string>& args,
    const LaunchParameters& launchParams,
    const std::string& sessionUrl,
    const boost::shared_ptr<rstudio::job_launcher::client::LauncherClient>&
        client,
    const core::http::ResponseHandler& responseHandler,
    const core::http::ErrorHandler& errorHandler,
    bool isSecureRequest = false);

core::Error launchSession(const core::r_util::SessionLaunchProfile& profile,
                          const std::vector<std::string>& args,
                          const core::json::JsonRpcRequest& jsonRequest,
                          const core::http::Request& request,
                          const core::http::ResponseHandler& responseHandler,
                          const core::http::ErrorHandler& errorHandler);

core::Error
sendJobSessionRequest(const core::http::Request& request,
                      const rstudio::job_launcher::impls::JobPtr& pJob,
                      const core::http::ResponseHandler& onResponse,
                      const core::http::ErrorHandler& onError,
                      const StaleEndpointHandler& onStaleEndpoint);

core::Error signRequest(core::http::Request& request);

boost::shared_ptr<rstudio::job_launcher::client::LauncherClient>
launcherClient();

bool getCachedSessionEndpoint(
    const std::string& sessionId,
    const std::string& username,
    rstudio::job_launcher::client::SessionEndpoint* pOutEndpoint);

void removeCachedSessionEndpoint(const std::string& sessionId,
                                 const std::string& username);

void cacheSessionEndpoint(
    const std::string& sessionId,
    const std::string& username,
    const rstudio::job_launcher::client::SessionEndpoint& endpoint);

bool launcherSessionsEnabled(bool checkLicense = true);

void removeSessionCaches(const std::string& sessionId,
                         const std::string& username);

namespace JobsEnabledCheck {
constexpr unsigned CHECK_MINIMAL = 0b00000000;
constexpr unsigned CHECK_LICENSE = 0b00000001;
constexpr unsigned CHECK_CALLBACK_SPECIFIED = 0b00000010;
constexpr unsigned CHECK_ALL = 0b11111111;
} // namespace JobsEnabledCheck

bool launcherJobsEnabled(unsigned checkFlags);

bool isLocalAddress(const std::string& address);

bool isLauncherLocal();

core::Error
getSessionIdFromJob(const rstudio::job_launcher::impls::JobPtr& pJob,
                    std::string* pSessionId);

std::string getEditorFromJob(const rstudio::job_launcher::impls::JobPtr& pJob);

core::Error getLaunchParameters(const core::json::JsonRpcRequest& jsonRequest,
                                LaunchParameters* pLaunchParams);

void initializeClusterCache(const std::string& username);

// creates a new launcher client
// in most cases, you should simply use the existing static launcher client
// which can be retrieved by invoking launcherClient()
boost::shared_ptr<rstudio::job_launcher::client::LauncherClient>
createLauncherClient(boost::asio::io_context& ioContext);

std::string formatCallbackAddress(const std::string& rawAddress,
                                  bool sslEnabled,
                                  const std::string& defaultPort);

void addRpcEnvVars(const core::http::Cookie& rpcCookie,
                   core::system::Options& env);

void updateSessionJobStatus(const std::string& sessionId, const std::string& jobStatus);

std::string getSessionJobStatus(const std::string& sessionId);

core::Error initialize();

void sendRpcToSession(const std::string& username, const std::string& sessionId, const std::string& cookieHeader, const std::string& csrfToken,
                      const std::string& method, const core::json::Array& params, const core::http::ResponseHandler& onResponse,
                      const core::http::ErrorHandler& onError);

} // namespace job_launcher
} // namespace server
} // namespace rstudio

#endif // SERVER_JOB_LAUNCHER_HPP
