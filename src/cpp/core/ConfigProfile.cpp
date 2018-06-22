/*
 * ConfigProfile.cpp
 *
 * Copyright (C) 2018 by RStudio, Inc.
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

#include <boost/algorithm/string.hpp>
#include <boost/property_tree/ptree.hpp>
#include <boost/property_tree/ini_parser.hpp>

#include <core/FileSerializer.hpp>

#include <core/ConfigProfile.hpp>

namespace rstudio {
namespace core {

using namespace core;
using namespace boost::property_tree;

Error ConfigProfile::load(const FilePath& filePath)
{
   std::string contents;

   Error error = readStringFromFile(filePath, &contents);
   if (error)
      return error;

   return parseString(contents);
}

Error ConfigProfile::parseString(const std::string& profileStr)
{
   // a profile might be embedded at the bottom of the string (document)
   // skip to the first section header denoted by [], throwing the previous contents away
   size_t startPos = profileStr.find('[');
   if (startPos == std::string::npos)
   {
      return systemError(boost::system::errc::protocol_error,
                         "No sections found",
                         ERROR_LOCATION);
   }

   std::string profileContents = profileStr.substr(startPos);
   std::istringstream stream{profileContents};
   ptree profileTree;

   // parse the profile (ini syntax)
   try
   {
      ini_parser::read_ini(stream, profileTree);
   }
   catch (const ini_parser_error& error)
   {
      return systemError(boost::system::errc::protocol_error,
                         "Could not parse config profile: " + error.message(),
                         ERROR_LOCATION);
   }

   // build section overrides
   for (const ptree::value_type& child : profileTree)
   {
      boost::optional<Level> matchingLevel;
      for (const Level& level : sections_)
      {
         if (boost::algorithm::starts_with(child.first, level.second))
         {
            matchingLevel = level;
            break;
         }
      }

      if (!matchingLevel)
      {
         return systemError(boost::system::errc::protocol_error,
                            "Invalid config section " + child.first,
                            ERROR_LOCATION);
      }

      std::string levelValue = child.first.substr(matchingLevel.get().second.size());
      for (const ptree::value_type val : child.second)
      {
         const std::string& paramName = val.first;
         std::string paramValue = val.second.get_value<std::string>();

         DefaultParamValuesMap::const_iterator defaultIter = defaultValues_.find(paramName);
         if (defaultIter == defaultValues_.end())
         {
            // we require every param to have a default value so error out here
            return systemError(boost::system::errc::protocol_error,
                               "Unknown param specified: " + paramName,
                               ERROR_LOCATION);
         }

         ParamValueMap::iterator iter = values_.find(paramName);
         if (iter == values_.end())
         {
            // param does not exist in the values map yet - create an entry for it
            Level level{matchingLevel.get().first, levelValue};
            LevelValues levelValues{{level, paramValue}};
            values_.insert({paramName,  levelValues});
         }
         else
         {
            // param exists - append level value
            LevelValues& levelValues = iter->second;
            Level level{matchingLevel.get().first, levelValue};
            levelValues[level] = paramValue;
         }
      }
   }

   return Success();
}

} // core
} // namespace rstudio
