/*
 * RuntimeJson.hpp
 *
 * Copyright (C) 2025 by Posit, PBC
 *
 * Unless you have received this program directly from Posit pursuant
 * to the terms of a commercial license agreement with Posit, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */
#ifndef RUNTIME_JSON_HPP
#define RUNTIME_JSON_HPP

#include "Runtime.hpp"
#include <shared_core/json/Json.hpp>
#include <shared_core/Error.hpp>

namespace rstudio {
namespace server {
namespace runtimes {

core::Result<core::json::Object> runtimeCreateToJson(const RuntimeCreate& runtimeCreate);
core::Error jsonToRuntimeCreate(const core::json::Object& jsonObj, RuntimeCreate& runtimeCreate);

core::Result<core::json::Object> runtimeToJson(const Runtime& runtime);
core::Error jsonToRuntime(const core::json::Object& jsonObj, Runtime& runtime);

core::Error jsonToRuntimeList(const core::json::Object& jsonObj, std::vector<Runtime>& runtimes);
core::Result<core::json::Array> runtimeListToJson(const std::vector<Runtime>& runtimes);

} // namespace runtimes
} // namespace server
} // namespace rstudio

#endif // RUNTIME_JSON_HPP