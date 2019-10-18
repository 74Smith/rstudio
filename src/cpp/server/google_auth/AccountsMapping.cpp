/*
 * AccountsMapping.cpp
 * 
 * Created by J.J. Allaire.
 * 
 * Copyright 2009 RStudio Inc. All rights reserved.
 * 
 */

#include "AccountsMapping.hpp"

#include <boost/foreach.hpp>
#include <boost/algorithm/string/case_conv.hpp>

#include <shared_core/Error.hpp>
#include <core/FileSerializer.hpp>

#include <server/ServerOptionsOverlay.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace google_auth {

namespace {



} // anonymous namespace

AccountsMapping& accountsMapping()
{
   static AccountsMapping instance;
   return instance;
}


std::string AccountsMapping::localUsername(const std::string& username)
{
   // default transformation is just to_lower
   std::string usernameLower = boost::algorithm::to_lower_copy(username);

   // do we have account mappings? if not just return lower
   if (!mappingsFile().exists())
      return usernameLower;

   // have we read the file that's on disk now or do we need a refresh?
   if (!isMappingsFileCurrent())
      updateMappings();

   // read from our map
   LOCK_MUTEX(mutex_)
   {
      std::map<std::string,std::string>::const_iterator it =
                                          mappings_.find(usernameLower);
      if (it != mappings_.end())
         return it->second;
      else
         return usernameLower;
   }
   END_LOCK_MUTEX

   // keep compiler happy
   return usernameLower;
}

bool AccountsMapping::isMappingsFileCurrent()
{
   std::time_t mappingsFileLastWrite = mappingsFile().getLastWriteTime();
   LOCK_MUTEX(mutex_)
   {
      return mappingsFileLastWrite == mappingsFileLastWrite_;
   }
   END_LOCK_MUTEX

   // keep compiler happy
   return true;
}

void AccountsMapping::updateMappings()
{
   // read mappings from disk
   FilePath mappingsFilePath = mappingsFile();
   std::time_t mappingsFileLastWrite = mappingsFilePath.getLastWriteTime();
   Mappings storedMappings;
   Error error = readStringMapFromFile(mappingsFilePath, &storedMappings);
   if (error)
   {
      LOG_ERROR(error);
      return;
   }

   // transform all of the keys to lowercase
   Mappings updatedMappings;
   BOOST_FOREACH(const Mappings::value_type& mapping, storedMappings)
   {
      updatedMappings.insert(
               std::make_pair(boost::algorithm::to_lower_copy(mapping.first),
                              mapping.second));
   }

   LOCK_MUTEX(mutex_)
   {
      mappingsFileLastWrite_ = mappingsFileLastWrite;
      mappings_ = updatedMappings;
   }
   END_LOCK_MUTEX
}

FilePath AccountsMapping::mappingsFile()
{
   return FilePath("/etc/rstudio/google-accounts");
}

} // namespace google_auth
} // namespace server
} // namespace rstudio


