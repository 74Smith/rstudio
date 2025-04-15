/*
 * ServerAuditedJobs.hpp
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

#ifndef SERVER_AUDITED_JOBS_HPP
#define SERVER_AUDITED_JOBS_HPP

#include <shared_core/Error.hpp>

#include "AuditedJobStore.hpp"

namespace rstudio {
namespace server {
namespace audited_jobs {

/**
 * @brief Retrieves the audited jobs store.
 */
IAuditedJobStore& auditedJobStore();

core::Error initialize();

} // namespace audited_jobs
} // namespace server
} // namespace rstudio

#endif
