/*
 * SessionCollabEdit.cpp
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

#include "SessionCollabEdit.hpp"

#include <boost/filesystem.hpp>
#include <sys/types.h>
#include <unistd.h>

#include <session/SessionModuleContext.hpp>

#define TMP_COLLAB_DIR "/tmp/rstudio-server/collab"

using namespace rstudio::core;

namespace rstudio {
namespace session {
namespace modules { 
namespace collab {
namespace {

// a map of source database IDs to the active sentries that represent them
std::map<std::string, FilePath> s_activeSentries;

// given a document path, return the location of its sentry file
FilePath sentryFromDoc(FilePath document)
{
   // if the file is in
   //   ~/foo/bar.txt
   // the sentry is
   //   /tmp/rstudio-server/collab/home/users/foo/bar.txt/1234.sentry
   //
   // where '1234' is our process ID--this is used to ensure that we only ever
   // read/write our own sentries, not those owned by other sessions
   return FilePath(TMP_COLLAB_DIR).childPath(
            module_context::resolveAliasedPath(
               document.absolutePath()).absolutePath().substr(1))
            .childPath(boost::lexical_cast<std::string>(getpid())
                       + ".sentry");

}

void onUpdateDocument(boost::shared_ptr<source_database::SourceDocument> pDoc)
{
   // ignore documents that don't have a filesystem location
   std::string path = pDoc->path();
   if (path.empty())
      return;

   // ignore documents for which we already have an active sentry
   if (s_activeSentries.find(pDoc->id()) != s_activeSentries.end())
      return;

   // ensure the sentry directory exists (TODO: probably need to ensure this
   // creates sufficiently permissive access bits)
   FilePath sentryPath = sentryFromDoc(FilePath(path));
   sentryPath.parent().ensureDirectory();

   // create the sentry itself with trivial content
   boost::shared_ptr<std::ostream> pStream;
   Error error = sentryPath.open_w(&pStream);
   if (error)
   {
      LOG_ERROR(error);
      return;
   }
   *pStream << std::endl;

   // add to the list of known active sentries
   s_activeSentries[pDoc->id()] = sentryPath;
}

void onCloseDocument(const std::string& id)
{
   // clean up the sentry if we have one
   std::map<std::string, FilePath>::iterator it = s_activeSentries.find(id);
   if (it != s_activeSentries.end())
   {
      // remove the sentry
      it->second.remove();

      // remove any parent directories that are now empty, up to the collab
      // directory itself
      FilePath parent = it->second.parent();
      std::vector<FilePath> children;
      Error err;
      while (parent.absolutePath() != TMP_COLLAB_DIR) {
         err = parent.children(&children);
         if (err)
         {
            LOG_ERROR(err);
            break;
         }
         // if this directory no longer has files, remove it and proceed up
         // one level; otherwise, stop now
         if (children.size() == 0)
         {
            parent.remove();
            parent = parent.parent();
         }
         else
            break;
      }

      s_activeSentries.erase(it);
   }
}

void onCloseAllDocuments()
{
   // remove any remaining invalidated sentries
   for (std::map<std::string, FilePath>::iterator it = s_activeSentries.begin();
        it != s_activeSentries.end();
        it++)
   {
      onCloseDocument(it->first);
   }
}

} // anonymous namespace

Error initialize()
{
   using namespace session::module_context;

   source_database::events().onDocUpdated.connect(bind(onUpdateDocument, _1));
   source_database::events().onDocRemoved.connect(bind(onCloseDocument, _1));
   source_database::events().onRemoveAll.connect(onCloseAllDocuments);

   return Success();
}

} // namespace collab
} // namespace modules
} // namespace session
} // namespace rstudio
