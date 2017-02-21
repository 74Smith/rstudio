/*
 * SessionOverlay.cpp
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

#include "SessionOverlay.hpp"

#include <core/Error.hpp>
#include <core/Exec.hpp>

#include "SessionCollabEdit.hpp"
#include "SessionCollabNotebook.hpp"
#include "MultiSession.hpp"
#include "MultiVersion.hpp"
#include "ProjectUsers.hpp"
#include "ProjectSharing.hpp"
#include "ConsoleAudit.hpp"
#include "TutorialApi.hpp"
#include "ServerRpc.hpp"
#include "DistributedEvents.hpp"

using namespace rstudio::core ;

namespace rstudio {
namespace session {  
namespace modules {
namespace overlay {

namespace {


} // anonymous namespace

Error initialize()
{
   using namespace rstudio::core;

   ExecBlock initialize;
   initialize.addFunctions()
         (modules::collab::initialize)
         (modules::collab::notebook::initialize)
         (modules::multi_session::initialize)
         (modules::multi_version::initialize)
         (modules::server_rpc::initialize)
         (modules::project_users::initialize)
         (modules::project_sharing::initialize)
         (modules::audit::console::initialize)
         (modules::tutorial_api::initialize)
         (modules::distributed_events::initialize);

   return initialize.execute();
}

bool isSuspendable()
{
   return modules::collab::isSuspendable();
}

} // namespace overlay
} // namespace modules
} // namespace session
} // namespace rstudio
