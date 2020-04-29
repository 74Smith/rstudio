/*
 * SessionDistributedEvents.hpp
 *
 * Copyright (C) 2009-15 by RStudio, PBC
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

#include <core/DistributedEvents.hpp>
#include <shared_core/Error.hpp>
#include <core/http/URL.hpp>

#include <session/SessionScopes.hpp>
#include <session/SessionDistributedEvents.hpp>
#include <session/SessionOptions.hpp>
#include <session/SessionOptionsOverlay.hpp>
#include <session/SessionModuleContext.hpp>
#include <session/projects/SessionProjects.hpp>

namespace rstudio {
namespace session {

using namespace core;

namespace {

inline Error emitDistributedEvent(const std::string& targetType,
                                  const std::string& target,
                                  const DistributedEvent& distEvt)
{
   std::string serverAddress = options().getOverlayOption(kRServerAddress);

   if (serverAddress.empty())
   {
      return distributed_events::emitDistributedEvent(targetType, target, distEvt);
   }
   else
   {
      http::URL url(serverAddress);

      if (!url.isValid())
      {
         // not a url - we assume this is just a hostname or IP address
         std::string tcpPort = options().getOverlayOption(kRServerTcpPort);
         return distributed_events::emitDistributedEvent(
                  targetType, target, distEvt, serverAddress, tcpPort, false, false);
      }
      else
      {
         // valid url - combine url path with requested endpoint
         bool verifySslCerts = options().getOverlayOption(kRServerVerifySslCerts) == "1";
         return distributed_events::emitDistributedEvent(
                  targetType, target, distEvt, url.hostname(), url.portStr(), url.protocol() == "https", verifySslCerts, url.path());
      }
   }
}

} // anonymous namespace

// emit a distributed event to all sessions associated with the current project
inline Error emitDistributedProjectEvent(const DistributedEvent& distEvt)
{
   // function for converting our project path to an ID
   r_util::FilePathToProjectId filePathToProjectId =
               session::filePathToProjectId(options().userScratchPath(),
                                      FilePath(options().getOverlayOption(
                                                  kSessionSharedStoragePath)));
   std::string projectId = filePathToProjectId(
            module_context::createAliasedPath(
               projects::projectContext().directory())).asString();

   return emitDistributedEvent(kDistEvtTargetProject, projectId, distEvt);
}

// emit a distributed event to a specific session ID
inline Error emitDistributedSessionEvent(const std::string &sessionId,
                                         const DistributedEvent &distEvt)
{
   return emitDistributedEvent(kDistEvtTargetSession, sessionId, distEvt);
}

} // namespace session
} // namespace rstudio

#endif // SESSION_DISTRIBUTED_EVENTS_HPP

