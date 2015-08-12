/*
 * SessionOptionsOverlay.cpp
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

#include <session/SessionOptionsOverlay.hpp>
#include <session/projects/SessionProjectSharing.hpp>

using namespace rstudio::core ;

namespace rstudio {
namespace session {

void Options::addOverlayOptions(
                           boost::program_options::options_description* pOpt)
{
   using namespace boost::program_options;

   pOpt->add_options()
      (kFilebasePath,
       value<std::string>(&overlayOptions_[kFilebasePath])
                          ->default_value("bin/filebase"),
       "path to filebase (collaborative server) binary")
      (kProjectSharingSessionOption,
       value<std::string>(&overlayOptions_[kProjectSharingSessionOption])
                         ->default_value("1"),
       "allow users to share their projects")
      (kSharedStoragePath,
       value<std::string>(&overlayOptions_[kSharedStoragePath])
                          ->default_value("/var/lib/rstudio-server"),
       "path to shared storage directory");
}

bool Options::validateOverlayOptions(std::string* pErrMsg)
{
   FilePath filebasePath(getOverlayOption(kFilebasePath));
   if (!filebasePath.exists())
   {
      *pErrMsg = "Specified '" kFilebasePath "' file not found (" +
                 filebasePath.absolutePath() + ")";
      return false;
   }

   // it's acceptable to configure the server without shared storage, so only
   // validate the path if one was provided
   std::string sharedStorageDir = getOverlayOption(kSharedStoragePath);
   if (!sharedStorageDir.empty())
   {
      FilePath sharedStoragePath(sharedStorageDir);
      if (!sharedStoragePath.exists())
      {
         // attempt to create the shared storage path if it doesn't exist
         Error error = sharedStoragePath.ensureDirectory();
         if (error)
         {
            *pErrMsg = "Specified '" kSharedStoragePath "' directory (" +
                       sharedStorageDir + ") does not exist and could not be "
                       "created: " + error.summary();
            return false;
         }
      }
   }
   return true;
}

void Options::resolveOverlayOptions()
{
   resolvePath(resourcePath_, &overlayOptions_[kFilebasePath]);
}

bool Options::allowOverlay() const
{
   return false;
}

} // namespace session
} // namespace rstudio
