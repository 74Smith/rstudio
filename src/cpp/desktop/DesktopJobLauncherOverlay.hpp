/*
 * DesktopJobLauncherOverlay.hpp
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

#ifndef DESKTOP_JOB_LAUNCHER_OVERLAY_HPP
#define DESKTOP_JOB_LAUNCHER_OVERLAY_HPP

#include <string>

#include <core/http/AsyncClient.hpp>
#include <core/json/Json.hpp>

#include "DesktopMainWindow.hpp"
#include "DesktopSessionServersOverlay.hpp"

namespace rstudio {
namespace desktop {

class JobLauncherImpl;

class JobLauncher
{
public:
    explicit JobLauncher(MainWindow* pMainWindow);

    core::Error startLauncherJobStatusStream(const std::string& jobId,
                                             const boost::function<void(bool)>& onSuccess,
                                             core::http::ErrorHandler& onError);

    core::Error stopLauncherJobStatusStream(const std::string& jobId,
                                            const boost::function<void(bool)>& onSuccess,
                                            core::http::ErrorHandler& onError);

    core::Error controlLauncherJob(const std::string& jobId,
                                   const std::string& operation,
                                   const boost::function<void(bool)>& onSuccess,
                                   core::http::ErrorHandler& onError);

    core::Error submitLauncherJob(const core::json::Object& launcherJob,
                                  const boost::function<void(const core::json::Object&)>& onSuccess,
                                  core::http::ErrorHandler& onError);

    core::Error getJobs(const std::vector<std::string>& fields,
                        const std::vector<std::string>& statuses,
                        const std::vector<std::string>& tags,
                        const boost::function<void(const core::json::Array&)>& onSuccess,
                        core::http::ErrorHandler& onError);

    core::Error validateJobsConfig(const boost::function<void(bool)>& onSuccess,
                                   core::http::ErrorHandler& onError);

    core::Error getJobContainerUser(const boost::function<void(const core::json::Object&)>& onSuccess,
                                    core::http::ErrorHandler& onError);

    void setSessionServer(const SessionServer& sessionServer);

private:
    boost::shared_ptr<JobLauncherImpl> pImpl_;
};


} // namespace desktop
} // namespace rstudio

#endif // DESKTOP_JOB_LAUNCHER_OVERLAY_HPP

