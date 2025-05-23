/*
 * ServerMetricsOverlay.hpp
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

#include <sstream>

#include "shared_core/Error.hpp"


namespace rstudio {
namespace server {
namespace metrics {
namespace overlay {

core::Error initialize();
void appendOverlayData(std::stringstream & out);

} // namespace overlay
} // namespace metrics
} // namespace server
} // namespace rstudio
