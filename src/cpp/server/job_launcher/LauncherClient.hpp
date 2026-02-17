/*
 * LauncherClient.hpp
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

#ifndef LAUNCHER_CLIENT_HPP
#define LAUNCHER_CLIENT_HPP

#include <boost/asio/io_context.hpp>
#include <boost/regex.hpp>

#include <core/http/AsyncClient.hpp>

#include "Job.hpp"

namespace rstudio {
namespace job_launcher {
namespace client {

struct SessionEndpoint
{
   std::string host;
   std::string port;
   std::string protocol;
};

typedef std::list<SessionEndpoint> SessionEndpoints;

typedef boost::function<void(const core::json::Object&)> GetInfoCompletionHandler;
typedef boost::function<void(const core::json::Object&)> GetClusterCompletionHandler;
typedef boost::function<void(const core::json::Object&)> GetUserCompletionHandler;
typedef boost::function<void(const std::vector<std::string>&)> GetJobNetworkCompletionHandler;
typedef boost::function<void(const std::string&, bool)> GetSessionPortCompletionHandler;
typedef boost::function<void(const impls::JobPtr&)> GetJobCompletionHandler;
typedef boost::function<void(const std::vector<impls::JobPtr>&)> GetJobsCompletionHandler;
typedef boost::function<void(const SessionEndpoints&, const impls::JobPtr&)> GetSessionEndpointsCompletionHandler;
typedef boost::function<void(int)> GetSessionExitCodeCompletionHandler;
typedef boost::function<void(const std::string &)> GetMetricsCompletionHandler;
typedef boost::function<void()> ControlJobCompletionHandler;
typedef boost::function<bool(const std::string&, const std::string&)> OnJobStatusHandler;
typedef boost::function<bool(const core::json::Object&)> OnJobsStatusHandler;
typedef boost::function<bool(const core::json::Object&)> OnJobOutputHandler;
typedef boost::function<bool(const core::json::Object&)> OnJobResourceUtilizationHandler;
typedef boost::function<void()> SetLoadBalancerNodesCompletionHandler;

typedef boost::function<boost::regex(const impls::JobPtr&)> GetPortRegexFromJob;

static const std::string JobOperationCancel   = "cancel";
static const std::string JobOperationKill     = "kill";
static const std::string JobOperationSuspend  = "suspend";
static const std::string JobOperationStop     = "stop";
static const std::string JobOperationResume   = "resume";

typedef boost::function<void(const core::Error&)> ErrorHandler;

namespace errc {

enum errc_t {
   Success = 0,
   InvalidStatusCode = 1,
   InvalidResponse = 2,
   ObjectNotFound = 3,
   JobFinished = 4
};

class LauncherClientErrorCategory : public boost::system::error_category
{
public:
   virtual const char * name() const BOOST_NOEXCEPT
   {
      return "launcher_client";
   }

   virtual std::string message(int ev) const
   {
      switch(ev)
      {
         case errc::Success:
            return "Method call succeeded";

         // indicates unknown status code errors not captured by other error states below
         case errc::InvalidStatusCode:
            return "Launcher service returned invalid status code";

         // parse failures, unexpected response bodies, etc.
         case errc::InvalidResponse:
            return "Launcher service returned invalid response";

         // requested object was not found - 404
         case errc::ObjectNotFound:
            return "Requested object was not found";

         case errc::JobFinished:
            return "Job finished";

         default:
            BOOST_ASSERT(false);
            return "Unknown error type";
      }
   }
};

} // namespace errc
} // namespace client
} // namespace job_launcher
} // namespace rstudio

namespace RSTUDIO_BOOST_NAMESPACE {
namespace system {
template <>
struct is_error_code_enum<rstudio::job_launcher::client::errc::errc_t>
{ static const bool value = true; };
} // namespace system
} // namespace boost

namespace rstudio {
namespace job_launcher {
namespace client {
namespace errc {

const boost::system::error_category& launcherCategory();

inline boost::system::error_code make_error_code(errc_t e)
{
   return boost::system::error_code(e, launcherCategory());
}

inline boost::system::error_condition make_error_condition(errc_t e)
{
   return boost::system::error_condition(e, launcherCategory());
}

} // namespace errc

class StreamHandle
{
public:
   StreamHandle(const boost::weak_ptr<core::http::IAsyncClient>& pWeakClient) :
      pWeakStreamClient_(pWeakClient)
   {
   }

   ~StreamHandle()
   {
      // ensure the stream is closed when this object dies
      if (boost::shared_ptr<core::http::IAsyncClient> pClient = pWeakStreamClient_.lock())
      {
         pClient->close();
      }
   }

private:
   boost::weak_ptr<core::http::IAsyncClient> pWeakStreamClient_;
};

typedef boost::shared_ptr<StreamHandle> StreamHandlePtr;

class LauncherClient : public boost::enable_shared_from_this<LauncherClient>
{
public:
   LauncherClient(boost::asio::io_context& ioContext_,
                  const std::string& unixSocketAddress);

   LauncherClient(boost::asio::io_context& ioContext_,
                  const std::string& tcpAddress,
                  const std::string& port,
                  bool useSsl,
                  bool verifySslCerts);

   core::Error initialize();

   core::Error getSessionJob(const std::string& sessionIdentifier,
                             const std::string& username,
                             bool includePending,
                             bool includeFinished,
                             const GetJobCompletionHandler& onComplete,
                             const ErrorHandler& onError);

   core::Error getSessionEndpoints(const std::string& sessionIdentifier,
                                   const std::string& containerPort,
                                   const std::string& username,
                                   const GetPortRegexFromJob& portRegexFromJobFunc,
                                   const GetSessionEndpointsCompletionHandler& onComplete,
                                   const ErrorHandler& onError,
                                   bool requirePortBound = false);

   core::Error getJobEndpoints(const std::string& jobId,
                               const std::string& publishedPort,
                               const std::string& username,
                               const boost::regex& portRegex,
                               const GetSessionEndpointsCompletionHandler& onComplete,
                               const ErrorHandler& onError,
                               bool requirePortBound = false);

   core::Error getInfo(const std::string& username,
                       const GetInfoCompletionHandler& onComplete,
                       const ErrorHandler& onError);

   core::Error getUser(const std::string& username,
                       const GetUserCompletionHandler& onComplete,
                       const ErrorHandler& onError);

   core::Error getCluster(const std::string& cluster,
                          const std::string& username,
                          const GetClusterCompletionHandler& onComplete,
                          const ErrorHandler& onError);

   core::Error getJobState(const std::string& jobId,
                           const std::vector<std::string>& fields,
                           const std::string& username,
                           const GetJobCompletionHandler& onComplete,
                           const ErrorHandler& onError);

   core::Error getJobs(const std::vector<std::string>& fields,
                       const std::vector<std::string>& statuses,
                       const std::vector<std::string>& tags,
                       const std::string& username,
                       const GetJobsCompletionHandler& onComplete,
                       const ErrorHandler& onError);

   core::Error getJobsStatus(const std::string& username,
                             const OnJobsStatusHandler& onJobStatus,
                             const ErrorHandler& onError,
                             StreamHandlePtr* pStreamHandle = nullptr,
                             const core::http::ConnectHandler& onConnect = core::http::ConnectHandler());

   core::Error getJobStatus(const std::string& jobId,
                            const std::string& username,
                            const OnJobStatusHandler& onJobStatus,
                            const ErrorHandler& onError,
                            StreamHandlePtr* pStreamHandle = nullptr);

   void sendRequestToEndpoints(const boost::shared_ptr<SessionEndpoints>& pEndpoints,
                               const boost::shared_ptr<const core::http::Request>& pRequest,
                               const std::string& sessionId,
                               const std::string& sessionSslCert,
                               const bool verifyCerts,
                               const std::string& verifyAddress,
                               const int connectionTimeout,
                               const core::http::ResponseHandler& onResponse,
                               const ErrorHandler& onError);

   core::Error commandJob(const std::string& jobId,
                          const std::string& username,
                          const std::string& command,
                          const ControlJobCompletionHandler& onComplete,
                          const ErrorHandler& onError);

   core::Error submitJob(const std::string& username,
                         const impls::Job& job,
                         const GetJobCompletionHandler& onComplete,
                         const ErrorHandler& onError);

   core::Error submitJob(const std::string& username,
                         const impls::Job& job,
                         const core::http::ResponseHandler& onComplete,
                         const ErrorHandler& errorHandler);

   core::Error getJobOutput(const std::string& jobId,
                            const std::string& username,
                            const OnJobOutputHandler& onOutput,
                            const ErrorHandler& onError,
                            StreamHandlePtr* pStreamHandle = nullptr);

   core::Error getJobOutput(const std::string& jobId,
                            const std::string& username,
                            const std::string& outputType,
                            const OnJobOutputHandler& onOutput,
                            const ErrorHandler& onError,
                            StreamHandlePtr* pStreamHandle = nullptr);

   core::Error getJobResourceUtilization(const std::string& jobId,
                                         const std::string& username,
                                         const OnJobResourceUtilizationHandler& onOutput,
                                         const ErrorHandler& onError,
                                         StreamHandlePtr* pStreamHandle = nullptr);

   core::Error getMetrics(const std::string& username,
                          const GetMetricsCompletionHandler& onComplete,
                          const ErrorHandler& onError);

   core::Error setLoadBalancerNodes(const std::string& username,
                                    const std::string& cluster,
                                    const core::json::Array& nodes,
                                    const SetLoadBalancerNodesCompletionHandler& onComplete,
                                    const ErrorHandler& onError);

private:
   std::string createLauncherAuthCookie(const std::string& username,
                                        const core::http::Request& request);

   bool chunkHandler(const core::http::Response& response,
                     const std::string& chunk,
                     boost::shared_ptr<std::string> pChunkBuffer,
                     const boost::function<void(void)>& cleanup,
                     const boost::function<bool(const core::json::Object&)>& onData,
                     const boost::function<void(const core::Error&)>& onError);

   void handleGetJobNetworkResponse(const core::http::Response& response,
                                    const std::string& jobId,
                                    const GetJobNetworkCompletionHandler& onComplete,
                                    const ErrorHandler& onError);

   // gets IP addresses / host info for a running job
   core::Error getJobNetwork(const std::string& jobId,
                             const std::string& username,
                             const GetJobNetworkCompletionHandler& onComplete,
                             const ErrorHandler& onError);

   void handleGetInfoResponse(const core::http::Response& response,
                              const GetInfoCompletionHandler& onComplete,
                              const ErrorHandler& onError);

   void handleGetUserResponse(const core::http::Response& response,
                              const GetUserCompletionHandler& onComplete,
                              const ErrorHandler& onError);

   void handleGetClustersResponse(const std::string& clusterName,
                                  const core::http::Response& response,
                                  const GetClusterCompletionHandler& onComplete,
                                  const ErrorHandler& onError);

   void handleGetJobResponse(const core::http::Response& response,
                             const std::string& jobId,
                             const GetJobCompletionHandler& onComplete,
                             const ErrorHandler& onError);

   void handleGetJobsResponse(const core::http::Response& response,
                              const GetJobsCompletionHandler& onComplete,
                              const ErrorHandler& onError);

   void handleControlJobResponse(const core::http::Response& response,
                                 const std::string& jobId,
                                 const ControlJobCompletionHandler& onComplete,
                                 const ErrorHandler& onError);

   void handleGetMetricsResponse(const core::http::Response& response,
                                  const GetMetricsCompletionHandler& onComplete,
                                  const ErrorHandler& onError);

   void handleSetLoadBalancerNodesResponse(const core::http::Response& response,
                                           const SetLoadBalancerNodesCompletionHandler& onComplete,
                                           const ErrorHandler& onError);

   core::Error getSessionPort(const std::string& jobId,
                              const std::string& username,
                              const boost::regex& portRegex,
                              const GetSessionPortCompletionHandler& onComplete,
                              const ErrorHandler& onError);

   core::Error getJobSessionEndpoints(const job_launcher::impls::JobPtr& pJob,
                                      const std::string& username,
                                      const boost::regex& portRegex,
                                      const GetSessionEndpointsCompletionHandler& onComplete,
                                      const ErrorHandler& onError);

   core::Error getJobSessionEndpoints(const job_launcher::impls::JobPtr& pJob,
                                      const std::string& publishedPort,
                                      const std::string& username,
                                      const boost::regex& portRegex,
                                      const GetSessionEndpointsCompletionHandler& onComplete,
                                      const ErrorHandler& onError,
                                      bool requirePortBound = false);

   void getEndpoints(const job_launcher::impls::JobPtr& pJob,
                     const std::string& containerPort,
                     const std::string& username,
                     const boost::regex& portRegex,
                     const GetSessionEndpointsCompletionHandler& onComplete,
                     const ErrorHandler& onError,
                     bool requirePortBound);

   boost::shared_ptr<core::http::IAsyncClient> launcherClient();

   typedef boost::shared_ptr<LauncherClient> SharedThis;

   enum SocketType
   {
      UnixSocket,
      TcpSocket,
      SslSocket
   };

   boost::asio::io_context& ioContext_;

   std::string address_;
   boost::optional<std::string> port_;
   SocketType socketType_;
   bool verifySslCerts_;

   boost::regex portRegex_;
   boost::regex jupyterRegex_;
};

std::string getJobEnvVar(const rstudio::job_launcher::impls::JobPtr pJob, const std::string envName);

// Compare two IP address strings, ordering by address family preference.
// When preferIpv6 is true, IPv6 addresses sort before IPv4; otherwise IPv4 sorts first.
// Within the same family, addresses are sorted lexicographically.
// Invalid addresses (that fail to parse) sort to the back.
bool compareIpAddresses(const std::string& ip1, const std::string& ip2, bool preferIpv6);

// Sort a vector of IP address strings by family preference then lexicographically.
void sortIpAddresses(std::vector<std::string>& ipAddresses, bool preferIpv6);

} // namespace client
} // namespace job_launcher
} // namespace rstudio

#endif // LAUNCHER_CLIENT_HPP
