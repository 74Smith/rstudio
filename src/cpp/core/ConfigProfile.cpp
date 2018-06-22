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
#include <boost/property_tree/ini_parser.hpp>
#include <boost/property_tree/ptree.hpp>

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

   // parse the profile (ini syntax)
   ptree profileTree;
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
         // if the section level starts with the defined section name
         // from a prior call to addSections, we have a matching section level
         if (boost::algorithm::starts_with(child.first, level.second))
         {
            matchingLevel = level;
            break;
         }
      }

      if (!matchingLevel)
      {
         // no matching section level - it was not specified and is thus
         // an erroneous section
         return systemError(boost::system::errc::protocol_error,
                            "Invalid config section " + child.first,
                            ERROR_LOCATION);
      }

      std::map<std::string, std::string> values;
      for (const ptree::value_type val : child.second)
      {
         // check to see if the parameter within the section has been registered
         const std::string& paramName = val.first;

         DefaultParamValuesMap::const_iterator defaultIter = defaultValues_.find(paramName);
         if (defaultIter == defaultValues_.end())
         {
            // we require every param to have a default value / be registered so error out here
            return systemError(boost::system::errc::protocol_error,
                               "Unknown param specified: " + paramName,
                               ERROR_LOCATION);
         }

         values[paramName] = val.second.get_value<std::string>();
      }

      std::string levelValue = child.first.substr(matchingLevel.get().second.size());
      levels_.push_back({{matchingLevel.get().first, levelValue}, values});
   }

   // stable sort the levels in ascending level number
   // this will preserve the order of same-level section overrides
   std::stable_sort(
            levels_.begin(),
            levels_.end(),
            [](const LevelValues& a, const LevelValues& b) { return a.first.first < b.first.first; });

   return Success();
}

} // core
} // namespace rstudio
