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


} // namespace api
} // namespace workspaces
} // namespace session
} // namespace rstudio
