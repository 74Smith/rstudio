/*
 * AdminUi.hpp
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

#ifndef ADMIN_UI_HPP
#define ADMIN_UI_HPP

#include <functional>
#include <optional>

#include <core/Result.hpp>

#include "ConfigTypes.gen.hpp"

namespace rstudio {
namespace core {
class Error;
}
namespace server::admin_ui {

typedef std::function<void(const core::Result<Config>&)> ConfigCallback;

bool enabled();

/**
 * @brief Gets the current admin configuration.
 *
 * Returns the admin configuration that was loaded from the admin service at startup.
 * This function is thread-safe and can be called from any thread.
 *
 * @return A Result containing the Config if successfully loaded, or an Error if the
 *         configuration failed to load or hasn't been loaded yet.
 */
const core::Result<Config>& getConfig();

/**
 * @brief Registers a callback to be invoked when the admin configuration is loaded.
 *
 * The callback will be invoked once during server startup when the admin service
 * becomes ready and the configuration is successfully loaded. This allows components
 * to initialize themselves based on the admin configuration without polling.
 *
 * @param callback A function that accepts the loaded configuration (or an error if
 *                 the configuration failed to load).
 *
 * Example usage:
 * ```cpp
 * admin_ui::registerConfigCallback([](const core::Result<admin_ui::Config>& configResult) {
 *    if (!configResult) {
 *       LOG_WARNING_MESSAGE("Admin configuration not available, using defaults");
 *       return;
 *    }
 *    const auto& config = configResult.get();
 *    // Use config to initialize your component
 * });
 * ```
 */
void registerConfigCallback(const ConfigCallback& callback);

core::Error initialize();

} // namespace server::admin_ui
} // namespace rstudio

#endif // ADMIN_UI_HPP
