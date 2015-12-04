/*
 * WorkspacesApi.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#include "WorkspacesApi.hpp"

#include <core/Error.hpp>
#include <core/system/Environment.hpp>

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

Error getRecentlyPublished(int maxRecords,
                           core::json::Array* pRecentlyPublished)
{
   // get the path to the rsconnect deployment history

   // first the main config dir
   FilePath configDir;
   std::string xdgConfigHome = core::system::getenv("XDG_CONFIG_HOME");
   if (!xdgConfigHome.empty())
   {
      configDir = FilePath::resolveAliasedPath(xdgConfigHome,
                                               options().userHomePath());
   }
   else
   {
      configDir = options().userHomePath().childPath(".config");
   }

   // if it doesn't exist return nothing
   if(!configDir.exists())
      return Success();

   // now the deployment history dcf file (return nothing if it doesn't exist)
   FilePath historyPath = configDir.childPath("R/connect/deployments/history.dcf");
   if (!historyPath.exists())
      return Success();


   //
   // TODO: we now have a path to the history dcf file, parse it and return
   // the specified number of records as json. See DcfParser here:
   //
   // https://github.com/rstudio/rstudio/blob/master/src/cpp/core/include/core/text/DcfParser.hpp
   //


   return Success();
}


} // namespace api
} // namespace workspaces
} // namespace session
} // namespace rstudio
