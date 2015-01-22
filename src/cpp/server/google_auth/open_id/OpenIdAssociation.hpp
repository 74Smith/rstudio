/*
 * OpenIdAssociation.hpp
 * 
 * Created by J.J. Allaire.
 * 
 * Copyright 2009 RStudio Inc. All rights reserved.
 * 
 */

#ifndef SERVER_ADDINS_GOOGLE_AUTH_OPEN_ID_ASSOCIATION_HPP
#define SERVER_ADDINS_GOOGLE_AUTH_OPEN_ID_ASSOCIATION_HPP

#include <string>
#include <vector>

#include <boost/date_time/posix_time/posix_time.hpp>

// NOTE this object exists as part of a cache shared accross threads so we
// defend std::string against ref-counting

namespace rstudio {
namespace server {
namespace google_auth {
namespace open_id {
  
class Association
{
public:
   Association() {}
   
   Association(const std::string& sessionType,
               const std::string& assocType,
               const std::string& assocHandle,
               const std::string& macKey,
               const boost::posix_time::ptime& expiresAt);
   
   virtual ~Association() {}
   
   Association(const Association& rhs)
   {
      assign(rhs);
   }
   
   Association& operator=(const Association& rhs)
   {
      if (&rhs != this)
      {
         assign(rhs);
      }
      return *this;
   }
   
   bool empty() const { return assocHandle_.empty(); }
   
   std::string sessionType() const { return std::string(sessionType_.c_str()); }
   std::string assocType() const { return std::string(assocType_.c_str()); }
   std::string assocHandle() const { return std::string(assocHandle_.c_str()); }
   std::string macKey() const { return std::string(macKey_.c_str()); }
   std::vector<unsigned char> macKeyBytes() const { return macKeyBytes_; }
   
   boost::posix_time::ptime expiresAt() const { return expiresAt_; }
   
   bool expired() const 
   {
      return boost::posix_time::second_clock::universal_time() >= expiresAt_;
   }
   
private:
   void assign(const Association& rhs)
   {
      assign(rhs.sessionType_, 
             rhs.assocType_,
             rhs.assocHandle_,
             rhs.macKey_,
             rhs.macKeyBytes_,
             rhs.expiresAt_);
   }
   
   void assign(const std::string& sessionType,
               const std::string& assocType,
               const std::string& assocHandle,
               const std::string& macKey,
               const std::vector<unsigned char>& macKeyBytes,
               const boost::posix_time::ptime& expiresAt)
   {
      sessionType_.assign(sessionType.data(), sessionType.size());
      assocType_.assign(assocType.data(), assocType.size());
      assocHandle_.assign(assocHandle.data(), assocHandle.size());
      macKey_.assign(macKey.data(), macKey.size());
      macKeyBytes_ = macKeyBytes;
      expiresAt_ = expiresAt;
   }
   
private:
   std::string sessionType_;
   std::string assocType_;
   std::string assocHandle_;
   std::string macKey_; 
   std::vector<unsigned char> macKeyBytes_;
   boost::posix_time::ptime expiresAt_;
};

} // namespace open_id
} // namespace google_auth
} // namespace server
} // namespace rstudio

#endif // SERVER_ADDINS_GOOGLE_AUTH_OPEN_ID_ASSOCIATION_HPP


