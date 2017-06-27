/*
 * SessionDistributedEvents.hpp
 *
 * Copyright (C) 2009-15 by RStudio, Inc.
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

#ifndef SESSION_DISTRIBUTED_EVENTS_HPP
#define SESSION_DISTRIBUTED_EVENTS_HPP

#define kDistributedEventsEndpoint "/distributed_events"
#define kDistEvtSecureCookie "event_secure_cookie"

#define kDistEvtTargetType "target_type"
#define kDistEvtTarget     "target"
#define kDistEvtEventType  "event_type"
#define kDistEvtEventData  "event_data"
#define kDistEvtOrigin     "origin_session"

#define kDistEvtTargetProject "project"
#define kDistEvtTargetSession "session"
#define kDistEvtTargetWorkspaces "workspaces"

namespace rstudio {
namespace session {

class DistributedEvent;

} // namespace session
} // namespace rstudio

#endif // SESSION_DISTRIBUTED_EVENTS_HPP

