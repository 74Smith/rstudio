/*
 * MonitorServer.hpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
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

#ifndef MONITOR_SERVER_HPP
#define MONITOR_SERVER_HPP

#include <boost/utility.hpp>
#include <core/FilePath.hpp>

#include <core/http/LocalStreamAsyncServer.hpp>

namespace core {
   class Error;
}

namespace monitor {

class Server : boost::noncopyable
{
public:
   Server(const std::string& name,
          const core::FilePath& localStreamPath)
      : httpServer_(name,
                    std::string(),
                    core::system::EveryoneReadWriteMode),
        localStreamPath_(localStreamPath)
   {
   }

private:
   core::http::LocalStreamAsyncServer httpServer_;
   const core::FilePath localStreamPath_;
};



} // namespace monitor

#endif // MONITOR_SERVER_HPP

