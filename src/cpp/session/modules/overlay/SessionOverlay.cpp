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

#include <boost/foreach.hpp>

#include <core/Error.hpp>
#include <core/Exec.hpp>

#include <core/system/Environment.hpp>

#include <core/r_util/RActiveSessions.hpp>

#include <r/RSexp.hpp>
#include <r/RRoutines.hpp>

#include <session/SessionScopes.hpp>
#include <session/SessionOptions.hpp>

#include "SessionCollabEdit.hpp"

using namespace rstudio::core ;

namespace rstudio {
namespace session {  
namespace modules {
namespace overlay {

namespace {


// get active sessions
SEXP rs_activeSessions()
{
   // sessions to return
   std::vector<std::string> activeSessions;

   // get referrer as the base url
   std::string hostPageUrl = core::system::getenv("RSTUDIO_HTTP_REFERER");

   // function for converting to session id
   r_util::ProjectIdToFilePath filePathToProjectId =
               session::filePathToProjectId(options().userScratchPath());

   using namespace core::r_util;
   ActiveSessions active(options().userScratchPath());
   std::vector<boost::shared_ptr<ActiveSession> > sessions = active.list();
   BOOST_FOREACH(boost::shared_ptr<ActiveSession> pSession, sessions)
   {
      // project
      std::string project = pSession->project();

      // session scope from project
      r_util::SessionScope scope = r_util::SessionScope::fromProject(
                           project, pSession->id(), filePathToProjectId);

      // create url
      std::string url = r_util::createSessionUrl(hostPageUrl, scope);

      // add to map
      activeSessions.push_back(project + ": " + url);
   }


   // return the map
   r::sexp::Protect rProtect;
   return r::sexp::create(activeSessions, &rProtect);

}



} // anonymous namespace

Error initialize()
{
   using namespace rstudio::core;

   // regsiter rs_activeSessions
   r::routines::registerCallMethod(
            "rs_activeSessions",
            (DL_FUNC) rs_activeSessions,
            0);

   ExecBlock initialize;
   initialize.addFunctions()
         (modules::collab::initialize);

   return initialize.execute();
}

} // namespace overlay
} // namespace modules
} // namespace session
} // namespace rstudio
