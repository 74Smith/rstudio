/*
 * ProcessSupervisor.hpp
 *
 * Copyright (C) 2017 by RStudio, Inc.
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

#ifndef SPAWNER_IMPLS_PROCESS_SUPERVISOR_HPP
#define SPAWNER_IMPLS_PROCESS_SUPERVISOR_HPP

#include <core/system/PosixProcess.hpp>

namespace rstudio {
namespace spawner {
namespace impls {
namespace process_supervisor {

void init(boost::asio::io_service& ioService);
boost::shared_ptr<core::system::AsioProcessSupervisor> get();

} // namespace process_supervisor
} // namespace impls
} // namespace spawner
} // namespace rstudio

#endif // SPAWNER_IMPLS_PROCESS_SUPERVISOR_HPP
