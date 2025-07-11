/*
 * ServerMetrics.hpp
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

#ifndef SERVER_METRICS_HPP
#define SERVER_METRICS_HPP

#include <boost/shared_ptr.hpp>
#include <boost/date_time/posix_time/posix_time.hpp>
#include <prometheus/registry.h>

#include <shared_core/Error.hpp>

namespace rstudio {
namespace core {
namespace http {

class Request;
class Response;
class AsyncServerStatsProvider;

} // namespace http
} // namespace core

namespace server {
namespace metrics {

constexpr const char* kEditorRStudio = "rstudio-pro";
constexpr const char* kEditorJupyter = "jupyter";
constexpr const char* kEditorVSCode = "vscode";
constexpr const char* kEditorPositron = "positron";
constexpr const char* kEditorUnknown = "unknown";

constexpr const char* kJobTypeR = "R";
constexpr const char* kJobTypePython = "python";
constexpr const char* kJobTypeUnknown = "unknown";

void handle(const core::http::Request& request, core::http::Response* pResponse);

boost::shared_ptr<prometheus::Registry> registry();

// prometheus-cpp has no native convention for "just-in-time" collectors, so we
// have to keep track of them ourselves.
void registerCollector(boost::shared_ptr<prometheus::Collectable> collector);

std::string prefix();

boost::shared_ptr<core::http::AsyncServerStatsProvider> statsProvider();

std::string editorFromSessionContextEditor(const std::string& editor);

void sessionLaunch(const std::string& editor, const std::string & guid);

void sessionStart(const std::string& editor, const std::string& username, boost::posix_time::time_duration startDuration);

void sessionStartConnect(const std::string& editor, const std::string& username, boost::posix_time::time_duration startDuration);

void sessionExit(const std::string& editor, const std::string& state,
                 boost::posix_time::time_duration duration);

void setActiveUserSessionCount(int count);

void workbenchJobLaunch(const std::string& jobType, bool isAudited);

core::Error initialize();

} // namespace metrics
} // namespace server
} // namespace rstudio

#endif // SERVER_METRICS_HPP
