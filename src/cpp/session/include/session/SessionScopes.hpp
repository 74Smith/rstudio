/*
 * SessionScopes.hpp
 *
 * Copyright (C) 2009-2015 by RStudio, Inc.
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

// Everything is defined inine here so we can share code between
// rsession and rworkspace without linking

#ifndef SESSION_SCOPES_HPP
#define SESSION_SCOPES_HPP

#include <boost/bind.hpp>
#include <boost/foreach.hpp>

#include <core/FilePath.hpp>
#include <core/FileSerializer.hpp>
#include <core/StringUtils.hpp>
#include <core/system/System.hpp>

#ifndef _WIN32
#include <core/system/FileMode.hpp>
#endif

#include <core/r_util/RSessionContext.hpp>

#include <session/projects/ProjectsSettings.hpp>
#include <session/projects/SessionProjectSharing.hpp>

// these macros obfuscate user IDs, with the goal of making it difficult to
// a) know that a number is a user ID (with UIDs near UID_MIN this is otherwise
//    obvious);
// b) twiddle a URL or other artifact to make it refer to a specific user, even
//    if you know their UID on the system
//
// the "magic numbers" 34117 and 22363 form a modular multiplicative inverse
// (many such pairs exist)
//
// *not* cryptographically secure
#define OBFUSCATE_USER_ID(x)    ((x * 34117) % 65535)
#define DEOBFUSCATE_USER_ID(x)  ((x * 22363) % 65535)

#define kUserIdLen 4

namespace rstudio {
namespace session {

class ProjectId
{
public:
   ProjectId(const std::string& idIn, const std::string& userIdIn):
      id(idIn), userId(userIdIn)
   {}
   ProjectId(const std::string &idIn):
      id(idIn), userId(obfuscatedUserId(::getuid()))
   {}
   std::string id;
   std::string userId;
};

namespace {

inline core::FilePath projectIdsFilePath(const core::FilePath& userScratchPath)
{
   core::FilePath filePath = userScratchPath.childPath(
                                    kProjectsSettings "/project-id-mappings");
   core::Error error = filePath.parent().ensureDirectory();
   if (error)
      LOG_ERROR(error);
   return filePath;
}

inline std::map<std::string,std::string> projectIdsMap(
                                       const core::FilePath& projectIdsPath)
{
   std::map<std::string,std::string> idMap;
   if (projectIdsPath.exists())
   {
      core::Error error = core::readStringMapFromFile(projectIdsPath, &idMap);
      if (error)
         LOG_ERROR(error);
   }
   return idMap;
}

inline std::string toFilePath(const ProjectId& projectId,
                              const core::FilePath& userScratchPath,
                              const core::FilePath& sharedStoragePath)
{
   uid_t uid = deobfuscatedUserId(projectId.userId);
   if (uid == 0 || uid == ::getuid())
   {
      // this project belongs to us; get our local id map
      core::FilePath projectIdsPath = projectIdsFilePath(userScratchPath);
      std::map<std::string,std::string> idMap = projectIdsMap(projectIdsPath);

      // return the file path (empty if not found)
      return idMap[projectId.id];
   }
   else
   {
      // this project does not belong to us; see if it has an entry in shared
      // storage
      core::FilePath projectEntryPath =
            sharedStoragePath.complete(projectId.userId +
                                       projectId.id + kProjectEntryExt);
      if (projectEntryPath.exists())
      {
         std::string path;
         Error error = core::readStringFromFile(projectEntryPath, &path);
         if (error)
            LOG_ERROR(error);
         else
            return path;
      }
   }
   return "";
}

inline ProjectId toProjectId(const std::string& projectDir,
                             const core::FilePath& userScratchPath)
{
   // get the id map
   core::FilePath projectIdsPath = projectIdsFilePath(userScratchPath);
   std::map<std::string,std::string> idMap = projectIdsMap(projectIdsPath);

   // look for this value
   typedef std::map<std::string,std::string>::value_type ProjId;
   BOOST_FOREACH(ProjId projId, idMap)
   {
      if (projId.second == projectDir)
      {
         std::string projectId = projId.first;
         if (projectId.length() == kProjectIdLen)
            return ProjectId(projId.first);
         else if (projectId.length() == kUserIdLen + kProjectIdLen)
            return ProjectId(projId.first.substr(kUserIdLen) +
                             projId.first.substr(0, kUserIdLen));
      }
   }

   // if we didn't find it then we need to generate a new one (loop until
   // we find one that isn't already in the map)
   std::string id;
   while (id.empty())
   {
      std::string candidateId = core::r_util::generateScopeId();
      if (idMap.find(candidateId) == idMap.end())
         id = candidateId;
   }

   // add it to the map then save the map
   idMap[id] = projectDir;
   core::Error error = core::writeStringMapToFile(projectIdsPath, idMap);
   if (error)
      LOG_ERROR(error);

   // ensure the file has restrictive permissions
#ifndef _WIN32
   error = core::system::changeFileMode(projectIdsPath,
                                        core::system::UserReadWriteMode);
   if (error)
      LOG_ERROR(error);
#endif

   // return the id
   return id;
}


} // anonymous namespace

inline std::string obfuscatedUserId(uid_t uid)
{
   std::ostringstream ustr;
   ustr << std::setw(kUserIdLen) << std::setfill('0') << std::hex
        << OBFUSCATE_USER_ID(uid);
   return ustr.str();
}

inline uid_t deobfuscatedUserId(const std::string& userId)
{
   // shortcut if user ID is not known
   if (userId.empty())
      return 0;

   // attempt to parse user id
   long uid = strtol(userId.c_str(), NULL, 16);

   // collapse all error cases
   if (uid == LONG_MAX || uid == LONG_MIN)
      uid = 0;
   else if (uid != 0)
      uid = DEOBFUSCATE_USER_ID(uid);
   return uid;
}

inline core::r_util::ProjectIdToFilePath projectIdToFilePath(
                                    const core::FilePath& userScratchPath,
                                    const core::FilePath& sharedProjectPath)
{
   return boost::bind(toFilePath, _1, _2, userScratchPath, sharedProjectPath);
}

inline core::r_util::FilePathToProjectId filePathToProjectId(
                                    const core::FilePath& userScratchPath)
{
   return boost::bind(toProjectId, _1, userScratchPath);
}

inline std::string projectToProjectId(
                            const core::FilePath& userScratchPath,
                            const std::string& project)
{
   if (project == kProjectNone)
      return kProjectNoneId;
   else
      return session::filePathToProjectId(userScratchPath)(project);
}



} // namespace session
} // namespace rstudio

#endif /* SESSION_SCOPES_HPP */
