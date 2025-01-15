/*
 * LauncherConfig.cpp
 *
 * Copyright (C) 2025 by Posit Software, PBC
 *
 * Unless you have received this program directly from Posit Software pursuant
 * to the terms of a commercial license agreement with Posit Software, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

#include "LauncherConfig.hpp"

#include "ConfigConstants.hpp"
#include "ConfigParams.hpp"

#include <string>

#include <boost/algorithm/string/predicate.hpp>
#include <boost/program_options.hpp>
#include <boost/regex.hpp>

#include <core/Algorithm.hpp>
#include <core/Log.hpp>
#include <core/StringUtils.hpp>
#include <core/FileSerializer.hpp>
#include <core/system/Xdg.hpp>
#include <shared_core/Error.hpp>


using namespace rstudio::core;

namespace rstudio {
namespace job_launcher {

// static shared pointer to hold singleton config instance
boost::shared_ptr<Config> s_config;

class Config::impl
{
   friend class Config;

   ConfigParams serverSettings_;

   std::string address_;
   std::string port_;
   bool enableSsl_;


   // initialize server top-level params
   void makeServerParams()
   {
      // server params
      serverSettings_.addConfigParam<std::string>(kConfigAddress, &address_, "ip/domain socket to bind to");
      serverSettings_.addConfigParam<std::string>(kConfigPort, &port_, "port to listen on", "");
      serverSettings_.addConfigParam<bool>(kEnableSsl, &enableSsl_, "enable/disable SSL", false);
   }

   core::Error addServerConfigValue(const std::string& key, const std::string& value)
   {
      Error error = serverSettings_.set(key, value);
      if (error)
         return error;

      return Success();
   }

public:

   core::Error read(const std::vector<std::string>& lines)
   {
      // parse config settings
      std::string section;
      bool inSection = false;
      for (const std::string& line : lines)
      {
         // skip comments and whitespace
         std::string trimmedLine = string_utils::trimWhitespace(line);
         if (boost::algorithm::starts_with(line, "#") || trimmedLine.empty())
            continue;

         // check for a section
         boost::regex re("\\[\\s*([\\d\\w\\-]+)\\s*\\]");
         boost::smatch matches;
         if (boost::regex_match(line, matches, re))
         {
            std::string name = string_utils::toLower(matches[1]);
            if (name == "server")
            {
               section = name;
            }
            else
            {
               continue;
            }
            inSection = true;
         }
         else if (inSection)
         {
            std::vector<std::string> lineParts;
            boost::algorithm::split(lineParts, line, boost::is_any_of("="));
            if (lineParts.size() != 2)
            {
               return systemError(boost::system::errc::protocol_error,
                                  "Invalid line: '" + line + "' in " kConfigFile " - Expected key=value format",
                                  ERROR_LOCATION);
            }

            std::string key = boost::algorithm::to_lower_copy(lineParts[0]);
            key = string_utils::trimWhitespace(key);
            std::string value = string_utils::trimWhitespace(lineParts[1]);

            if (section == "server")
            {
               if (key == kConfigAddress || key == kConfigPort || key == kEnableSsl)
               {
                  Error err = addServerConfigValue(key, value);
                  if (err)
                  {
                     return err;
                  }
               }
            }
         }
      }

      return Success();
   }

   impl()
   {
      makeServerParams();
   }
};

Config::Config() : pImpl_(new impl()) {}

Error Config::read()
{
   std::vector<std::string> lines;
   Error error = load(&lines);
   if (error)
   {
      error.addProperty("path", configSource());
      return error;
   }

   error = pImpl_->read(lines);
   if (error)
   {
      error.addProperty("path", configSource());
      return error;
   }

   return Success();
}


Error useFileConfig(const std::string& file)
{
   s_config.reset(new FileConfig(file));
   return Success();
}

Config& getConfig()
{
   if (!s_config)
   {
      // no configuration type explicitly set
      // return default file config
      Error error = useFileConfig(core::system::xdg::systemConfigFile(kConfigFile).getAbsolutePath());
      if (error)
         LOG_ERROR(error);
   }

   return *s_config;
}

core::Error FileConfig::load(std::vector<std::string>* pLines)
{
   // check for existence config file
   FilePath configFile(file_);
   if (!configFile.exists())
   {
      return systemError(boost::system::errc::no_such_file_or_directory,
                         "Job Launcher configuration file not found at " + file_,
                         ERROR_LOCATION);
   }

   // read file
   Error error = core::readStringVectorFromFile(configFile, pLines);
   return error;
}

const std::string& Config::address() const
{
   return pImpl_->address_;
}

const std::string& Config::port() const
{
   return pImpl_->port_;
}

bool Config::enableSsl() const
{
   return pImpl_->enableSsl_;
}


} // namespace job_launcher
} // namespace rstudio
