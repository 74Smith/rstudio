/*
 * ServerPasswordManager.hpp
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

#ifndef SERVER_PASSWORD_MANAGER_HPP
#define SERVER_PASSWORD_MANAGER_HPP

#include <boost/utility.hpp>

#include <core/Thread.hpp>
#include <server_core/SecureDictionary.hpp>

namespace rstudio {
namespace core {
   class Error;
}
}

namespace rstudio {
namespace server {

class PasswordManager;
PasswordManager& passwordManager();

class PasswordManager : boost::noncopyable
{
private:
   PasswordManager();
   friend PasswordManager& passwordManager();

public:
   core::Error initialize();

   bool isActive() const;

   void set(const std::string& username,
            const std::string& password);

   const char* get(const std::string& username);

   void remove(const std::string& username);

   void test();

private:
   boost::mutex mutex_;
   core::secure_dictionary::SecureDictionary dictionary_;
};


} // namespace server
} // namespace rstudio

#endif // SERVER_PASSWORD_MANAGER_HPP

