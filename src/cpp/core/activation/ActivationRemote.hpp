/*
 * ActivationRemote.hpp
 *
 * Copyright (C) 2009-17 by RStudio, Inc.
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

#ifndef CORE_ACTIVATION_REMOTE_HPP
#define CORE_ACTIVATION_REMOTE_HPP

#include <core/activation/Activation.hpp>
#include <core/activation/LicenseState.hpp>

#include <core/system/Process.hpp>
#include <core/Thread.hpp>

namespace rstudio {
namespace core {
namespace activation {

void acquireLicense(const FilePath& licenseManagerPath,
                    const std::string& retrySeconds,
                    RunProgramFunction runProgram,
                    thread::ThreadsafeValue<LicenseState>* pLicenseState);

} // namespace activation
} // namespace core
} // namespace rstudio

#endif // CORE_ACTIVATION_REMOTE_HPP
