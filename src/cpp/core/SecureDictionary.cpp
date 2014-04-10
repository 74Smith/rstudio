/*
 * SecureDictionary.cpp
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

// TODO: setRLimit for lockable

// TODO: what happens when we run out of lockable (just stop storing?)

// TODO: allow no exceptions out (always fault back to no cache)

// TODO: "disabled" mode where we do no caching? (or fall back to std::map)

#include <core/SecureDictionary.hpp>

#include <unistd.h>
#include <string.h>
#include <sys/mman.h>

#include <iostream>

#include <boost/interprocess/managed_external_buffer.hpp>
#include <boost/interprocess/allocators/allocator.hpp>
#include <boost/interprocess/containers/string.hpp>

#include <core/Error.hpp>
#include <core/Log.hpp>

namespace core {

namespace  {

// securely set memory
void *memset_s(void *v, int c, size_t n) {
  volatile char *p = (volatile char *)v;
  while (n--)
    *p++ = c;
  return v;
}

// typedef for a string with managed memory
using namespace boost::interprocess;
typedef boost::interprocess::basic_string <
               char,
               std::char_traits<char>,
               allocator<char, managed_external_buffer::segment_manager>
         > managed_string;


class ManagedStringDictionary
{
public:
   ManagedStringDictionary()
      : size_(0),
        pagesize_(0),
        pDataBuffer_(NULL),
        pAllocatedBuffer_(NULL)
   {
   }

   virtual ~ManagedStringDictionary()
   {
      try
      {
         clear();
      }
      catch(...)
      {
      }
   }

   Error initialize(std::size_t size)
   {
      // save size
      size_ = size;

      // mlock may require that address be a multiple of page size
      pagesize_ = ::sysconf(_SC_PAGESIZE);
      if (pagesize_ == -1)
         return systemError(errno, ERROR_LOCATION);

      // allocate with page size
      pAllocatedBuffer_ = ::malloc(size_ + 1 + pagesize_);
      if (pAllocatedBuffer_ == NULL)
      {
         return systemError(boost::system::errc::not_enough_memory,
                            ERROR_LOCATION);
      }

      // ensure alignment
      pDataBuffer_ = (void*)((((intptr_t)pAllocatedBuffer_ +
                                                    pagesize_ - 1)
                                   / pagesize_) * pagesize_);


      // do the mlock
      if (::mlock(pDataBuffer_, size_+1) != 0)
      {
         // capture error
         Error error = systemError(errno, ERROR_LOCATION);

         // clear the work we already did
         pDataBuffer_ = NULL;
         ::free(pAllocatedBuffer_);
         pAllocatedBuffer_ = NULL;

         // return the error
         return error;
      }

      // tie the memory to the managed buffer
      pManagedBuffer_.reset(new managed_external_buffer(
                                      create_only,
                                      pDataBuffer_,
                                      size_));

      return Success();
   }

   const std::size_t size() const
   {
      return size_;
   }

   managed_string* find_or_create(const std::string& key)
   {
      return pManagedBuffer_->find_or_construct<managed_string>(key.c_str())
            (pManagedBuffer_->get_segment_manager());
   }

   void copyTo(ManagedStringDictionary* pOther)
   {
      typedef managed_external_buffer::const_named_iterator const_named_it;
      const_named_it named_beg = pManagedBuffer_->named_begin();
      const_named_it named_end = pManagedBuffer_->named_end();

      for(; named_beg != named_end; ++named_beg){

         // name and value
         const managed_external_buffer::char_type *name_str = named_beg->name();
         std::size_t name_len = named_beg->name_length();
         std::string name(name_str, name_len);
         managed_string* value = (managed_string*)named_beg->value();

         pOther->find_or_create(name)->assign(value->begin(), value->end());
      }

   }

   void clear()
   {
      if (pDataBuffer_ != NULL)
      {
         if (::munlock(pDataBuffer_, size_+1) != 0)
            LOG_ERROR(systemError(errno, ERROR_LOCATION));

         pDataBuffer_ = NULL;
      }

      if (pAllocatedBuffer_ != NULL)
      {
         memset_s(pAllocatedBuffer_,
                  '\0',
                  size_ + 1 + pagesize_);

         ::free(pAllocatedBuffer_);

         pAllocatedBuffer_ = NULL;
      }
   }

private:
   std::size_t size_;
   long pagesize_;
   void* pDataBuffer_;
   void* pAllocatedBuffer_;
   boost::scoped_ptr<managed_external_buffer> pManagedBuffer_;
};



} // anonymous namespace



struct SecureDictionary::Impl
{
   Impl()
      : pDictionary_(new ManagedStringDictionary())
   {
   }
   boost::scoped_ptr<ManagedStringDictionary> pDictionary_;
};

SecureDictionary::SecureDictionary()
   : pImpl_(new Impl())
{
}

SecureDictionary::~SecureDictionary()
{
}

Error SecureDictionary::initialize(std::size_t bufferSize)
{
   return pImpl_->pDictionary_->initialize(bufferSize);
}

void SecureDictionary::clear()
{
   return pImpl_->pDictionary_->clear();
}

const char* SecureDictionary::get(const std::string& key)
{
   return pImpl_->pDictionary_->find_or_create(key)->c_str();
}

void SecureDictionary::set(const std::string& key, const std::string& value)
{
   try
   {
      pImpl_->pDictionary_->find_or_create(key)->assign(value.begin(),
                                                     value.end());
   }
   catch(const boost::interprocess::bad_alloc& e)
   {
      // allocate a new dictionary
      ManagedStringDictionary* pDict = new ManagedStringDictionary();
      Error error = pDict->initialize(pImpl_->pDictionary_->size() * 2);
      if (error)
      {
         delete pDict;
         LOG_ERROR(error);
         return;
      }

      // copy the old dictionary to it and then replace
      pImpl_->pDictionary_->copyTo(pDict);
      pImpl_->pDictionary_.reset(pDict);

      // try setting the value again
      try
      {
         pImpl_->pDictionary_->find_or_create(key)->assign(value.begin(),
                                                     value.end());
      }
      catch(const boost::interprocess::bad_alloc& e)
      {
         LOG_ERROR_MESSAGE("Unexpected error setting secure dictionary " +
                           std::string(e.what()));
      }
   }
   CATCH_UNEXPECTED_EXCEPTION
}


} // namespace core 



