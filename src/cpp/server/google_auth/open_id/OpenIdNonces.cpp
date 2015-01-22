/*
 * OpenIdNonces.cpp
 * 
 * Created by J.J. Allaire.
 * 
 * Copyright 2009 RStudio Inc. All rights reserved.
 * 
 */

#include "OpenIdNonces.hpp"

#include <boost/utility.hpp>

#include <boost/multi_index_container.hpp>
#include <boost/multi_index/ordered_index.hpp>
#include <boost/multi_index/identity.hpp>
#include <boost/multi_index/member.hpp>

#include <boost/date_time/posix_time/posix_time.hpp>

#include <core/Error.hpp>
#include <core/Log.hpp>
#include <core/Thread.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace google_auth {
namespace open_id {
   
namespace {
   
class NonceDatabase : boost::noncopyable
{   
public:
   NonceDatabase()
   :  cleanupCounter_(0),
      allowedTimeSkewMinutes_(30),
      cleanupInterval_(10)
   {
   }

   void initialize()
   {
   }
   
private:
   struct Nonce 
   {   
      std::string scopedValue;
      boost::posix_time::ptime expires;
      
      bool operator < (const Nonce& other) const 
      { 
         return this->scopedValue < other.scopedValue; 
      }
   };

public:
   bool checkNonce(const std::string& scope, const std::string& value)
   {
      // initialize the nonce (returns false if it is not the right format
      // or the timestamp falls outside of the allowed range)
      Nonce nonce ;
      if (!initNonce(scope, value, &nonce))
         return false;
      
      LOCK_MUTEX(mutex_)
      {
         // see if the nonce exists already in the database
         if (contains(nonce))
            return false;
         
         // store the nonce
         insert(nonce);
         
         // return success
         return true;
      }
      END_LOCK_MUTEX
      
      // keep compiler happy
      return false;       
   }
   
private:
   
   bool initNonce(const std::string& scope, 
                  const std::string& value,
                  Nonce* pNonce)
   {
      using namespace boost::posix_time;
      time_input_facet dateFacet(1); 
      dateFacet.format("%Y-%m-%dT%H:%M:%SZ");
      std::stringstream dateStream;
      dateStream.str(value);
      dateStream.imbue(std::locale(dateStream.getloc(), &dateFacet));
      ptime timestamp(not_a_date_time);
      dateStream >> timestamp ;
      
      // don't initialize if there is no timestamp
      if (timestamp.is_not_a_date_time())
         return false;
      
      // check against minutes window
      time_duration validDuration = minutes(allowedTimeSkewMinutes_);
      ptime currentTime = second_clock::universal_time();
      if ( ( timestamp < (currentTime - validDuration) ) ||
          ( timestamp > (currentTime + validDuration) ) )
      {
         // don't initialize if the timestamp falls outside the valid duration
         return false;
      }
      
      // scoped value is simple string concat
      pNonce->scopedValue = scope + value;
      
      // expires is the latest possible time (need to do window * 2 
      // because we accept older timestamps which we don't want to 
      // immediately expire)
      pNonce->expires = timestamp + minutes(allowedTimeSkewMinutes_ * 2);
      
      return true;
   }
   
   // not synchronized because this is a private member and mutexes are 
   // not recursive -- callers must synchronize
   bool contains(const Nonce& nonce)
   {
      return identityIndex().find(nonce) != identityIndex().end();
   }
   
   // not synchronized because this is a private member and mutexes are 
   // not recursive -- callers must synchronize
   void insert(const Nonce& nonce)
   {
      // insert the nonce
      nonces_.insert(nonce);
      
      // perform periodic cleanup
      if (++cleanupCounter_ >= cleanupInterval_)
      {
         // reset the cleanup counter
         cleanupCounter_ = 0;
         
         // get an iterator to first still valid nonce
         using namespace boost::posix_time;
         NoncesByExpires::iterator stillValidPos = 
         expiresIndex().lower_bound(second_clock::universal_time()); 
         
         // erase invalid nonces
         expiresIndex().erase(expiresIndex().begin(), stillValidPos);
      }
   }
   
private:

   struct identity {};
   struct expires {};
   
   typedef boost::multi_index::multi_index_container<
      
      Nonce,
      
      boost::multi_index::indexed_by<
      
         boost::multi_index::ordered_unique<
            boost::multi_index::tag<identity>,
            boost::multi_index::identity<Nonce>
         >,
      
         boost::multi_index::ordered_non_unique<
            boost::multi_index::tag<expires>,
            boost::multi_index::member<Nonce, 
                                       boost::posix_time::ptime, 
                                       &Nonce::expires> 
         >
      >
   > Nonces;
   
   typedef Nonces::index<identity>::type NoncesByIdentity;
   typedef Nonces::index<expires>::type NoncesByExpires;
   
   NoncesByIdentity& identityIndex() { return nonces_.get<identity>(); }
   NoncesByExpires& expiresIndex() { return nonces_.get<expires>(); }   
      
private:
   boost::mutex mutex_;
   Nonces nonces_;
   int cleanupCounter_;
   const int allowedTimeSkewMinutes_;
   const int cleanupInterval_;
};

// static nonce database
NonceDatabase s_nonceDatabase;
   
} // anonymous namespace

// we include this useless call to initialize so that we ensure proper/threadsafe
// initialization of the static NonceDatabase prior to first use
void initializeNonceDatabase()
{
   s_nonceDatabase.initialize();
}

bool checkNonce(const std::string& scope, const std::string& value)
{
   // validate
   // pass c_str to eliminate any chance of ref counting of strings
   return s_nonceDatabase.checkNonce(scope.c_str(), value.c_str());    
}

} // namespace open_id
} // namespace google_auth
} // namespace server
} // namespace rstudio


