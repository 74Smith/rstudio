/*
 * AccountsMapping.hpp
 * 
 * Created by J.J. Allaire.
 * 
 * Copyright 2009 RStudio Inc. All rights reserved.
 * 
 */

#ifndef SERVER_GOOGLE_AUTH_ACCOUNTS_MAPPING_HPP
#define SERVER_GOOGLE_AUTH_ACCOUNTS_MAPPING_HPP

#include <string>
#include <map>

#include <boost/utility.hpp>

#include <core/Thread.hpp>

namespace rstudio {
namespace core {
   class FilePath;
}
}

namespace rstudio {
namespace server {
namespace google_auth {

class AccountsMapping;
AccountsMapping& accountsMapping();

class AccountsMapping : boost::noncopyable
{
private:
   AccountsMapping() : mappingsFileLastWrite_(0) {}
   friend AccountsMapping& accountsMapping();

public:
   std::string localUsername(const std::string& username);

private:
   bool isMappingsFileCurrent();
   void updateMappings();
   core::FilePath mappingsFile();

private:
   boost::mutex mutex_;
   typedef std::map<std::string,std::string> Mappings;
   Mappings mappings_;
   std::time_t mappingsFileLastWrite_;
};

} // namespace google_auth
} // namespace server
} // namespace rstudio

#endif // SERVER_GOOGLE_AUTH_ACCOUNTS_MAPPING_HPP


