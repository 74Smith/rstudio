/*
 * DbOptions.hpp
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

#ifndef DB_OPTIONS_HPP
#define DB_OPTIONS_HPP

#include <string>

#include <boost/utility.hpp>

namespace rstudio {
namespace core {
   class ProgramStatus;
}
}

namespace rstudio {
namespace db {

struct ApiTokenArgs {
   std::string type;
   std::string name;
   int duration;
   std::string token;
   std::string tokenEnv;
   std::string tokenHash;
   std::string tokenHashEnv;
   int readOnly;   // 0 by default or > 0 if --read-only is provided
   std::string permission; // the strings: 'READ' or 'WRITE'
};

// singleton
class Options;
Options& options();
   
class Options : boost::noncopyable
{
private:
   Options() {}
   friend Options& options();
   // COPYING: boost::noncopyable
   
public:
   core::ProgramStatus read(int argc, char * const argv[]);

   core::ProgramStatus readGenerateApiTokenArgs(int argc, char * const argv[]);

   core::ProgramStatus readRevokeApiTokenArgs(int argc, char * const argv[]);

   std::string command() const
   {
      return command_;
   }

   std::string user() const
   {
      return user_;
   }

   bool isAdmin() const
   {
      return isAdmin_;
   }

   std::string node() const
   {
      return nodeId_;
   }

   std::string awsRoleArns() const
   {
      return awsRoleArnString_;
   }

   bool force() const
   {
      return force_;
   }

   ApiTokenArgs& apiTokenArgs()
   {
      return apiTokenArgs_;
   }

private:
   std::string command_;
   std::string user_;
   std::string databaseConfigFile_;
   std::string nodeId_;
   std::string awsRoleArnString_;

   bool isAdmin_;
   bool force_;

   // For generate-api-token
   ApiTokenArgs apiTokenArgs_;
};

} // namespace db
} // namespace rstudio

#endif // DB_OPTIONS_HPP

