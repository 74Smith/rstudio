/*
 * NetworkStateListener.hpp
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

#ifndef LAUNCHER_IMPLS_LOCAL_NETWORK_STATE_LISTENER_HPP
#define LAUNCHER_IMPLS_LOCAL_NETWORK_STATE_LISTENER_HPP

#include <shared_core/Error.hpp>
#include <core/Thread.hpp>

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace local {

class NetworkStateListener
{
public:
   NetworkStateListener(const boost::function<void(void)>& onNetworkStateChanged);
   virtual ~NetworkStateListener();

   void initialize();

private:
   boost::atomic_bool stop_;
   boost::function<void(void)> onNetworkStateChanged_;
   boost::thread netlinkThread_;

   void netlinkThread();
   core::Error readEvent(int socket);
};

} // namespace local
} // namespace impls
} // namespace job_launcher
} // namespace rstudio

#endif // LAUNCHER_IMPLS_LOCAL_NETWORK_STATE_LISTENER_HPP
