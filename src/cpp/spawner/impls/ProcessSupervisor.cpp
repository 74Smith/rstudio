/*
 * ProcessSupervisor.cpp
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

#include <impls/ProcessSupervisor.hpp>

namespace rstudio {
namespace spawner {
namespace impls {
namespace process_supervisor {

boost::shared_ptr<core::system::AsioProcessSupervisor> s_instance;

void init(boost::asio::io_service& ioService)
{
   s_instance.reset(new core::system::AsioProcessSupervisor(ioService));
}

boost::shared_ptr<core::system::AsioProcessSupervisor> get()
{
   BOOST_ASSERT(s_instance);
   return s_instance;
}

} // namespace process_supervisor
} // namespace impls
} // namespace spawner
} // namespace rstudio
