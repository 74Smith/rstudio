/*
 * NetworkStateListener.cpp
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

#include "NetworkStateListener.hpp"

#include <asm/types.h>
#include <sys/socket.h>
#include <unistd.h>
#include <net/if.h>
#include <netinet/in.h>
#include <linux/netlink.h>
#include <linux/rtnetlink.h>
#include <sys/time.h>
#include <sys/types.h>

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace local {

using namespace core;

Error NetworkStateListener::readEvent(int socket)
{
   char buff[4096];
   struct iovec iov = { buff, sizeof buff };
   struct sockaddr_nl snl;
   struct msghdr msg = { (void *) &snl, sizeof snl, &iov, 1, NULL, 0, 0 };

   int ret = -1;
   do
   {
      ret = recvmsg(socket, &msg, 0);

      if (ret < 0)
      {
         // the socket is non blocking so return if we've read everything
         if (errno == EWOULDBLOCK || errno == EAGAIN)
            return Success();

         if (errno == EINTR)
         {
            // socket read was interrupted, so keep retrying
            continue;
         }

         // other statuses indicate an error we cannot recover from
         return systemError(errno, "Could not read netlink socket event", ERROR_LOCATION);
      }

      // handle multiple messages per receive call
      for (struct nlmsghdr* netlinkMsg = (struct nlmsghdr*)buff;
           NLMSG_OK(netlinkMsg, (unsigned int)ret);
           netlinkMsg = NLMSG_NEXT(netlinkMsg, ret))
      {
         if (netlinkMsg->nlmsg_type == NLMSG_DONE)
            return Success();

         if (netlinkMsg->nlmsg_type == NLMSG_ERROR)
         {
            // we encountered an error
            return systemError(boost::system::errc::bad_message, "Received netlink error", ERROR_LOCATION);
         }
      }
   } while(ret == -1);

   // something changed with the network interfaces
   return Success();
}

void NetworkStateListener::netlinkThread()
{
   while (true)
   {
      int netlinkSocket = -1;

      auto cleanup = [&](const Error& error)
      {
         if (netlinkSocket >= 0)
            close(netlinkSocket);

         if (error)
         {
            LOG_ERROR(error);

            // attempt to restart the listening process in five seconds
            boost::this_thread::sleep_for(boost::chrono::seconds(5));
         }
      };

      netlinkSocket = socket(AF_NETLINK, SOCK_RAW, NETLINK_ROUTE);
      if (netlinkSocket < 0)
      {
         cleanup(systemError(errno, "Could not open netlink socket", ERROR_LOCATION));
         continue;
      }

      struct sockaddr_nl addr;
      memset ((void *) &addr, 0, sizeof (addr));

      addr.nl_family = AF_NETLINK;
      addr.nl_pid = getpid();
      addr.nl_groups = RTMGRP_IPV4_IFADDR | RTMGRP_IPV6_IFADDR;

      if (bind(netlinkSocket, (struct sockaddr*)&addr, sizeof(addr)) < 0)
      {
         cleanup(systemError(errno, "Could not bind netlink socket", ERROR_LOCATION));
         continue;
      }

      while (true)
      {
         if (stop_)
         {
            cleanup(Success());
            return;
         }

         fd_set readFds;
         FD_ZERO(&readFds);
         FD_CLR(netlinkSocket, &readFds);
         FD_SET(netlinkSocket, &readFds);

         struct timeval tv;
         tv.tv_sec = 1;
         tv.tv_usec = 0;

         int ret = select(FD_SETSIZE, &readFds, NULL, NULL, &tv);
         if (ret == -1)
         {
            int err = errno;
            if (err == EINTR)
            {
               // temporarily interrupted by signal handling - just retry the operation
               continue;
            }

            // some other error indicates something serious we cannot recover from
            cleanup(systemError(err, "Could not read netlink socket", ERROR_LOCATION));
            break;
         }
         else if (ret)
         {
            // successful read occurred
            Error error = readEvent(netlinkSocket);
            if (error)
            {
               cleanup(error);
               break;
            }

            // notify listener that network has changed
            onNetworkStateChanged_();
         }
      }
   }
}

NetworkStateListener::NetworkStateListener(const boost::function<void ()>& onNetworkStateChanged) :
   stop_(false),
   onNetworkStateChanged_(onNetworkStateChanged)
{
}

void NetworkStateListener::initialize()
{
   // create a thread to handle communication over the netlink socket
   thread::safeLaunchThread(boost::bind(&NetworkStateListener::netlinkThread, this), &netlinkThread_);
}

NetworkStateListener::~NetworkStateListener()
{
   // stop the listen thread
   stop_ = true;

   // wait for the thread to exit
   netlinkThread_.timed_join(boost::posix_time::seconds(3));
}

} // namespace local
} // namespace impls
} // namespace job_launcher
} // namespace rstudio
