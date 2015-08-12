/*
 * ProjectSharing.cpp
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

#include <core/Error.hpp>

#include <session/SessionModuleContext.hpp>
#include <session/projects/SessionProjects.hpp>

#include "ProjectSharing.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace session {
namespace modules {
namespace project_sharing {

namespace {

}

Error initialize()
{
   using namespace session::module_context;

   // this module is not useful outside a project
   if (!projects::projectContext().hasProject())
      return Success();

   return Success();
}

} // namespace project_sharing
} // namespace modules
} // namespace session
} // namespace rstudio
