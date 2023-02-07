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
#include <prometheus/registry.h>

namespace rstudio {
namespace core {
namespace http {

class Request;
class Response;

} // namespace http
} // namespace core

namespace server {
namespace metrics {

void handle(const core::http::Request& request, core::http::Response* pResponse);

boost::shared_ptr<prometheus::Registry> registry();

// prometheus-cpp has no native convention for "just-in-time" collectors, so we
// have to keep track of them ourselves.
void registerCollector(boost::shared_ptr<prometheus::Collectable> collector);

std::string prefix();

void httpStart();

void httpEnd(const core::http::Request& request, const core::http::Response& response);

void initialize();

} // namespace metrics
} // namespace server
} // namespace rstudio

#endif // SERVER_METRICS_HPP

