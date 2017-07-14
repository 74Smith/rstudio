/*
 * KeyValuePairCollection.cpp
 *
 * Copyright (C) 2017 by RStudio, Inc.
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

#include <core/KeyValuePairCollection.hpp>

#include <boost/foreach.hpp>
#include <boost/algorithm/string.hpp>
#include <boost/tokenizer.hpp>

#include <core/Log.hpp>
#include <core/FilePath.hpp>
#include <core/SafeConvert.hpp>
#include <core/FileSerializer.hpp>

namespace rstudio {
namespace core {

bool KeyValuePairCollection::parse(const std::string& input)
{
   // parse key-value pairs from the initialized delimiters
   // quoted strings or escaped delimiters are not split
   std::vector<std::string> keyValuePairs;

   std::string pairDelimiter = std::string(1, pairDelimiter_);
   std::vector<std::string> tokens;
   boost::escaped_list_separator<char> separator("\\", pairDelimiter, "\"");

   typedef boost::tokenizer<boost::escaped_list_separator<char> > Tokenizer;
   Tokenizer tok(input, separator);
   for (Tokenizer::iterator it = tok.begin(); it != tok.end(); ++it)
       keyValuePairs.push_back(*it);

   BOOST_FOREACH(const std::string& keyValuePair, keyValuePairs)
   {
      size_t pos = keyValuePair.find(keyValueDelimiter_);
      if (pos == std::string::npos)
      {
         return false;
      }

      std::string key = keyValuePair.substr(0, pos);
      std::string value = keyValuePair.substr(pos + 1);

      keyValuePairsMap_[key] = value;
   }

   return true;
}
   
bool KeyValuePairCollection::contains(const std::string& name) const
{
   return keyValuePairsMap_.find(name) != keyValuePairsMap_.end();
}
   
std::string KeyValuePairCollection::get(const std::string& name,
                                        const std::string& defaultValue) const
{
   std::map<std::string,std::string>::const_iterator pos = keyValuePairsMap_.find(name);
   if (pos != keyValuePairsMap_.end())
      return (*pos).second ;
   else
      return defaultValue ;
}
   
int KeyValuePairCollection::getInt(const std::string& name, int defaultValue) const
{
   std::string value = get(name) ;
   if (value.empty())
       return defaultValue ;
   else
       return safe_convert::stringTo<int>(value, defaultValue);
}

double KeyValuePairCollection::getDouble(const std::string& name, double defaultValue) const
{
   std::string value = get(name) ;
   if (value.empty())
       return defaultValue ;
   else
       return safe_convert::stringTo<double>(value, defaultValue);
}

bool KeyValuePairCollection::getBool(const std::string& name, bool defaultValue) const
{
   std::string value = get(name) ;
   if (value.empty())
      return defaultValue ;
   else
      return safe_convert::stringTo<bool>(value, defaultValue);
}   

}
}



