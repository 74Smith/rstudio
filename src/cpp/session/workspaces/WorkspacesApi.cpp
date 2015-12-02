/*
 * WorkspacesApi.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#include "WorkspacesApi.hpp"

#include <core/Error.hpp>

#include <session/SessionWorkspaces.hpp>

#include "WorkspacesOptions.hpp"

using namespace rstudio::core ;

namespace rstudio {
namespace session {
namespace workspaces {
namespace api {

namespace {



} // anonymous namespace

json::Array getActiveSessions(const std::string& hostPageUrl)
{
   return session::workspaces::getActiveSessions(
            options().userHomePath(),
            options().userScratchPath(),
            options().sharedStoragePath(),
            hostPageUrl);
}

Error createNewSession(const std::string& hostPageUrl,
                       std::string* pNewSessionUrl)
{
   // allocate a new session
   using namespace r_util;
   std::string id;
   ActiveSessions sessions(options().userScratchPath());
   Error error = sessions.create(kProjectNone, "~", &id);
   if (error)
      return error;

   // get the session scope
   r_util::SessionScope scope = r_util::SessionScope::projectNone(id);

   // return the url
   *pNewSessionUrl = r_util::createSessionUrl(hostPageUrl, scope);
   return Success();
}

Error getRecentProjects(core::json::Array* pRecentProjects)
{
   return session::workspaces::getRecentProjects(
            options().userScratchPath(),
            pRecentProjects);
}

Error getSharedProjects(int maxRecords,
                        core::json::Array* pSharedProjects)
{
   return session::workspaces::getSharedProjects(
            maxRecords,
            options().sharedStoragePath(),
            pSharedProjects);
}


} // namespace api
} // namespace workspaces
} // namespace session
} // namespace rstudio
