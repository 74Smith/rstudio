/*
 * SessionCollabNotebook.cpp
 *
 * Copyright (C) 2022 by RStudio, PBC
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
#include "../rmarkdown/NotebookChunkDefs.hpp"
#include "../rmarkdown/SessionRmdNotebook.hpp"

#include <session/SessionModuleContext.hpp>
#include <session/SessionSourceDatabase.hpp>
#include <session/SessionDistributedEvents.hpp>
#include <session/prefs/UserState.hpp>

#include <core/DistributedEvents.hpp>
#include <shared_core/json/Json.hpp>

#define kDocPath   "doc_path"
#define kContextId "context_id"
#define kChunkId   "chunk_id"
#define kChunkLabel "chunk_label"
#define kChunkCode "chunk_code"

using namespace rstudio::core;

namespace rstudio {
namespace session {
namespace modules { 
namespace collab {
namespace notebook {
namespace {

void onChunkExecCompleted(const std::string& docId, const std::string& chunkId,
      const std::string& chunkCode, const std::string& chunkLabel,
      const std::string& contextId)
{
   // only broadcast our own executions
   if (contextId != prefs::userState().contextId())
      return;

   FilePath path;
   Error error = source_database::getPath(docId, &path);
   if (error)
   {
      LOG_ERROR(error);
      return;
   }

   json::Object evt; 
   evt[kDocPath]   = path.getAbsolutePath();
   evt[kContextId] = contextId;
   evt[kChunkId]   = chunkId;
   evt[kChunkCode] = chunkCode;
   evt[kChunkLabel] = chunkLabel;

   emitDistributedProjectEvent(DistributedEvent(DistEvtNotebookChunkOutput,
                                                evt,
                                                module_context::activeSession().id()));
}

void onDistributedEvent(const DistributedEvent& event)
{
   Error error;
   if (event.type() == DistEvtNotebookChunkOutput)
   {
      std::string docId, docPath, contextId, chunkId, chunkCode, chunkLabel;
      error = json::readObject(event.data(),
                               kDocPath,   docPath,
                               kContextId, contextId,
                               kChunkId,   chunkId,
                               kChunkCode,    chunkCode,
                               kChunkLabel,   chunkLabel);
      if (error)
      {
         LOG_ERROR(error);
         return;
      }
      error = source_database::getId(FilePath(docPath), &docId);
      if (!error)
      {
         rmarkdown::notebook::events().onChunkExecCompleted(
               docId, chunkId, chunkCode, chunkLabel, contextId);
      }
   }
}

} // anonymous namespace

Error amendNotebookCollabProps(const std::string& docId, 
                               core::json::Object *pObj)
{
   std::string docPath;
   Error error = source_database::getPath(docId, &docPath);
   if (error)
      return error;
   core::json::Object chunkDefs;
   error = rmarkdown::notebook::getChunkValues(docPath, docId, &chunkDefs);
   if (error)
      return error;
   (*pObj)[kChunkDefs] = chunkDefs;
   return Success();
}

Error initialize()
{
   rmarkdown::notebook::events().onChunkExecCompleted.connect(
         onChunkExecCompleted);

   module_context::events().onDistributedEvent.connect(onDistributedEvent);

   return Success();
}

} // namespace notebook
} // namespace collab
} // namespace modules
} // namespace session
} // namespace rstudio
