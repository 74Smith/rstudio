/*
 * SecureDictionary.hpp
 *
 * Copyright (C) 2009-18 by RStudio, Inc.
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

#ifndef SERVER_CORE_SECURE_DICTIONARY_HPP
#define SERVER_CORE_SECURE_DICTIONARY_HPP

#include <boost/utility.hpp>
#include <boost/scoped_ptr.hpp>

#include <core/system/PosixSystem.hpp>

namespace rstudio {
namespace core {

class Error;

namespace secure_dictionary {

class SecureDictionary : boost::noncopyable {
public:
   SecureDictionary();
   virtual ~SecureDictionary();

   Error allocate(std::size_t initialSize = 0);
   void deallocate();

   const char* get(const std::string& key) const;

   Error set(const std::string& key, const std::string& value);

   void remove(const std::string& key);
   void removeAll();

private:
   class Impl;
   boost::scoped_ptr<Impl> pImpl_;
};

} // namespace secure_dictionary
} // namespace core 
} // namespace rstudio


#endif // SERVER_CORE_SECURE_DICTIONARY_HPP

