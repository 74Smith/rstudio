/*
 * KeyValuePairCollection.hpp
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

#ifndef CORE_KEY_VALUE_PAIR_COLLECTION_HPP
#define CORE_KEY_VALUE_PAIR_COLLECTION_HPP

#include <string>
#include <map>

#include <boost/utility.hpp>
#include <boost/function.hpp>

#include <core/FilePath.hpp>

namespace rstudio {
namespace core {

class KeyValuePairCollection : boost::noncopyable
{
public:
   KeyValuePairCollection(char pairDelimiter = ',',
                          char keyValueDelimiter = '=') :
                             pairDelimiter_(pairDelimiter),
                             keyValueDelimiter_(keyValueDelimiter) {}

   virtual ~KeyValuePairCollection() {}
   // COPYING: boost::noncopyable

   bool parse(const std::string& input);

public:
   bool contains(const std::string& name) const;
   std::string get(const std::string& name, 
                   const std::string& defaultValue = std::string()) const;
   int getInt(const std::string& name, int defaultValue = 0) const;
   double getDouble(const std::string& name, double defaultValue = 0) const;
   bool getBool(const std::string& name, bool defaultValue = false) const;

   std::map<std::string, std::string> getMap() const { return keyValuePairsMap_; }

private:
   char pairDelimiter_;
   char keyValueDelimiter_;
   std::map<std::string, std::string> keyValuePairsMap_;
};

}
}

#endif // CORE_KEY_VALUE_PAIR_COLLECTION_HPP

