/*
 * SessionCollabNotebook.cpp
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

#include "SessionCollabEdit.hpp"
#include "SessionCollabNotebook.hpp"
#include "DistributedEvents.hpp"
#include "../rmarkdown/SessionRmdNotebook.hpp"


#include <session/SessionSourceDatabase.hpp>
#include <session/SessionUserSettings.hpp>

#include <core/json/Json.hpp>

#define kDocPath   "doc_path"
#define kContextId "context_id"
#define kChunkId   "chunk_id"

using namespace rstudio::core;

namespace rstudio {
namespace session {
namespace modules { 
namespace collab {
namespace notebook {
namespace {

void onChunkExecCompleted(const std::string& docId, const std::string& chunkId)
{
   FilePath path;
   Error error = source_database::getPath(docId, &path);
   if (error)
   {
      LOG_ERROR(error);
      return;
   }

   json::Object evt; 
   evt[kDocPath]   = path.absolutePath();
   evt[kContextId] = userSettings().contextId();
   evt[kChunkId]   = chunkId;

   distributed_events::emitDistributedProjectEvent(
      DistributedEvent(DistEvtNotebookChunkOutput, evt));
}

} // anonymous namespace

Error initialize()
{
   rmarkdown::notebook::events().onChunkExecCompleted.connect(
         onChunkExecCompleted);

   return Success();
}

} // namespace notebook
} // namespace collab
} // namespace modules
} // namespace session
} // namespace rstudio
