/*
 * DistributedEvents.hpp
 *
 * Copyright (C) 2009-16 by RStudio, Inc.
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

#ifndef DISTRIBUTED_EVENTS_HPP
#define DISTRIBUTED_EVENTS_HPP

#include <core/json/Json.hpp>

namespace rstudio {
namespace core {
   class Error;
}
}
 
namespace rstudio {
namespace session {

enum DistEvtType
{
   DistEvtUserJoined,
   DistEvtUserLeft,
   DistEvtUserChanged,
   DistEvtFollowStarted,
   DistEvtFollowEnded,
   DistEvtActiveFileChanged,
   DistEvtActiveFileMatched,
   DistEvtCollabStartRequested,
   DistEvtCollabStarted,
   DistEvtCollabEnded,
   DistEvtProjectACLChanged,
   DistEvtFileSaved, 
   DistEvtNotebookChunkOutput,
   DistEvtNotebookConsoleOutput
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

namespace modules {
namespace distributed_events {

core::Error emitDistributedProjectEvent(const DistributedEvent& evt);
core::Error emitDistributedSessionEvent(const std::string& sessionId,
                                        const DistributedEvent& evt);
core::Error initialize();

} // namespace distributed_events
} // namespace modules
} // namespace session
} // namespace rstudio

#endif // DISTRIBUTED_EVENTS_HPP

