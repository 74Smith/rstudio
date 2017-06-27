/*
 * DistributedEvents.hpp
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

#ifndef WORKSPACES_DISTRIBUTED_EVENTS_HPP
#define WORKSPACES_DISTRIBUTED_EVENTS_HPP

#include <core/json/Json.hpp>

namespace rstudio {
namespace core {
   class Error;

namespace http {
   class Request;
   class Response;
   class AsyncConnection;
}
}
}
 
namespace rstudio {
namespace session {
namespace workspaces {

enum DistEvtType
{
   DistEvtShutdownSessions,
   DistEvtKillSessions
};

class DistributedEvent
{
public:
   DistributedEvent(DistEvtType type, const core::json::Object& data):
      type_(type),
      data_(data)
   {
   }

   DistributedEvent(DistEvtType type, const core::json::Object& data,
                    const std::string& origin):
      type_(type),
      data_(data),
      origin_(origin)
   {
   }

   DistEvtType type() const
   {
      return type_;
   }

   const core::json::Object& data() const
   {
      return data_;
   }

   std::string origin() const
   {
      return origin_;
   }

private:
   DistEvtType type_;
   core::json::Object data_;
   std::string origin_;
};

namespace distributed_events {

core::Error fireDistributedEvent(boost::shared_ptr<core::http::AsyncConnection> pConnection);

core::Error emitDistributedEvent(const std::string& targetType,
                                 const std::string& target,
                                 const DistributedEvent& distEvt);
core::Error initialize();

} // namespace distributed_events
} // namespace workspaces
} // namespace session
} // namespace rstudio

#endif // WORKSPACES_DISTRIBUTED_EVENTS_HPP

