/*
 * SecureDictionary.cpp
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

#include <server_core/SecureDictionary.hpp>

#include <unistd.h>
#include <string.h>
#include <sys/mman.h>

#include <iostream>

#include <boost/bind/bind.hpp>
#include <boost/interprocess/managed_external_buffer.hpp>
#include <boost/interprocess/allocators/allocator.hpp>
#include <boost/interprocess/containers/string.hpp>

#include <shared_core/Error.hpp>
#include <core/Log.hpp>

using namespace boost::placeholders;

namespace rstudio {
namespace core {
namespace secure_dictionary {

class SecureDictionary::Impl
{
public:
   Impl()
      : size_(0),
        pagesize_(0),
        pDataBuffer_(NULL),
        pAllocatedBuffer_(NULL)
   {
   }

   virtual ~Impl()
   {
      try
      {
         deallocate();
      }
      catch(...)
      {
      }
   }

   Error allocate(std::size_t size)
   {
      // save size
      size_ = size;

      // mlock may require that address be a multiple of page size
      pagesize_ = ::sysconf(_SC_PAGESIZE);
      if (pagesize_ == -1)
         return systemError(errno, ERROR_LOCATION);

      // if size was 0 then default it to pagesize
      if (size_ == 0)
         size_ = pagesize_;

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

         // clear the data buffer
         pDataBuffer_ = NULL;

         // free and clear the underlying buffer
         ::free(pAllocatedBuffer_);
         pAllocatedBuffer_ = NULL;

         // return the error
         return error;
      }

      // tie the memory to the managed buffer
      using namespace boost::interprocess;
      try
      {
         pManagedBuffer_.reset(
           new managed_external_buffer(create_only,
                                       pDataBuffer_,
                                       size_)
         );
      }
      catch(const interprocess_exception& e)
      {
         return systemError(boost::system::errc::not_enough_memory,
                            e.what(),
                            ERROR_LOCATION);
      }

      return Success();
   }

   const std::size_t size() const
   {
      return size_;
   }

   const char* get(const std::string& key)
   {
      std::pair<managed_string*,std::size_t> ret =
                     pManagedBuffer_->find<managed_string>(key.c_str());
      if (ret.first != NULL)
         return ret.first->c_str();
      else
         return NULL;
   }

   Error set(const std::string& key, const std::string& value)
   {
      return set(key, value.begin(), value.end());
   }

   bool remove(const std::string& key)
   {
      return pManagedBuffer_->destroy<managed_string>(key.c_str());
   }

   void removeAll()
   {
      // accumulate all of the names
      std::vector<std::string> names;
      forEach(boost::bind(&Impl::appendName, _1, &names));

      // remove them
      std::for_each(names.begin(),
                    names.end(),
                    boost::bind(&Impl::remove, this, _1));
   }

   Error copyTo(Impl* pOther)
   {
      return forEach(boost::bind(&Impl::setManaged, pOther, _1, _2));
   }

   void deallocate()
   {
      if (pDataBuffer_ != NULL)
      {
         if (::munlock(pDataBuffer_, size_+1) != 0)
            LOG_ERROR(systemError(errno, ERROR_LOCATION));

         pDataBuffer_ = NULL;
      }

      if (pAllocatedBuffer_ != NULL)
      {
         secureMemset(pAllocatedBuffer_,
                      '\0',
                      size_ + 1 + pagesize_);

         ::free(pAllocatedBuffer_);

         pAllocatedBuffer_ = NULL;
      }
   }

private:

   // typedef for a managed string
   typedef boost::interprocess::basic_string <
      char,
      std::char_traits<char>,
      boost::interprocess::allocator<
         char,
         boost::interprocess::managed_external_buffer::segment_manager
      >
   > managed_string;

   template<typename Iter>
   Error set(const std::string& key, Iter begin, Iter end)
   {
      try
      {
         managed_string* pStr = pManagedBuffer_
               ->find_or_construct<managed_string>(key.c_str())(
                  pManagedBuffer_->get_segment_manager());

         pStr->assign(begin, end);
      }
      catch(const boost::interprocess::bad_alloc& e)
      {
         return systemError(boost::system::errc::not_enough_memory,
                            e.what(),
                            ERROR_LOCATION);
      }

      return Success();
   }

   Error setManaged(const std::string& key, managed_string* pValue)
   {
      return set(key, pValue->begin(), pValue->end());
   }

   Error forEach(boost::function<Error(const std::string&, managed_string*)> f)
   {
      using namespace boost::interprocess;

      typedef managed_external_buffer::const_named_iterator const_named_it;
      const_named_it named_beg = pManagedBuffer_->named_begin();
      const_named_it named_end = pManagedBuffer_->named_end();

      for(; named_beg != named_end; ++named_beg)
      {
         // name and value
         const managed_external_buffer::char_type *name_str = named_beg->name();
         std::size_t name_len = named_beg->name_length();
         std::string name(name_str, name_len);
         managed_string* value = (managed_string*)named_beg->value();

         Error error = f(name, value);
         if (error)
            return error;
      }

      return Success();
   }

   static Error appendName(const std::string& name,
                           std::vector<std::string>* pNames)
   {
      pNames->push_back(name);
      return Success();
   }

   static void* secureMemset(void *v, int c, size_t n) {
     volatile char *p = (volatile char *)v;
     while (n--)
       *p++ = c;
     return v;
   }


private:
   std::size_t size_;
   long pagesize_;
   void* pDataBuffer_;
   void* pAllocatedBuffer_;
   boost::scoped_ptr<boost::interprocess::managed_external_buffer>
                                                         pManagedBuffer_;
};

SecureDictionary::SecureDictionary()
   : pImpl_(new Impl())
{
}

SecureDictionary::~SecureDictionary()
{
   try
   {

   }
   catch(...)
   {
   }
}

Error SecureDictionary::allocate(std::size_t initialSize)
{
   return pImpl_->allocate(initialSize);
}

void SecureDictionary::deallocate()
{
   return pImpl_->deallocate();
}

const char* SecureDictionary::get(const std::string& key) const
{
   return pImpl_->get(key);
}

Error SecureDictionary::set(const std::string& key, const std::string& value)
{
   Error error = pImpl_->set(key, value);
   if (error.getCode() == boost::system::errc::not_enough_memory)
   {
      // allocate a new dictionary and copy the old one to it
      Impl* pDict = new Impl();
      Error error = pDict->allocate(pImpl_->size() * 2);
      if (!error)
      {
         error = pImpl_->copyTo(pDict);

         if (!error)
            pImpl_.reset(pDict);
      }

      // return error status
      return error;
   }
   else
   {
      return Success();
   }
}

void SecureDictionary::remove(const std::string& key)
{
   pImpl_->remove(key);
}

void SecureDictionary::removeAll()
{
   pImpl_->removeAll();
}

} // namespace secure_dictionary
} // namespace core 
} // namespace rstudio



