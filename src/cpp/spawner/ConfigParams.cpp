/*
 * ConfigParams.cpp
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

#include <boost/algorithm/string.hpp>
#include <boost/foreach.hpp>
#include <boost/lexical_cast.hpp>

#include <core/Error.hpp>
#include <core/StringUtils.hpp>
#include <spawner/ConfigParams.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace spawner {

core::Error ConfigParam::set(const std::string& value)
{
   if (!storeFunc_(value, storeTo_))
   {
      return systemError(boost::system::errc::invalid_argument,
                         "Configuration value for key " + key_ +
                         " is invalid. Value: " + value,
                         ERROR_LOCATION);
   }

   set_ = true;
   return Success();
}

core::Error ConfigParams::set(const std::string& key, const std::string& value)
{
   std::map<std::string, ConfigParam>::iterator iter = params_.find(key);
   if (iter == params_.end())
   {
      return systemError(boost::system::errc::invalid_argument,
                         "Parameter " + key + " not supported. Please remove it.",
                         ERROR_LOCATION);
   }

   return iter->second.set(value);
}

std::set<std::string> ConfigParams::unsetRequiredParams() const
{
   std::set<std::string> unsetParams;
   BOOST_FOREACH(const ParamMapValue& pair, params_)
   {
      if (pair.second.required_ && !pair.second.set_)
      {
         unsetParams.insert(pair.second.key_);
      }
   }

   return unsetParams;
}

core::Error ConfigParams::addConfigParam(const std::string& key, const std::string& desc, bool required,
                                         void* outParam, ConfigStoreFunc storeFunc)
{
   ConfigParam param(key, desc, required, outParam, storeFunc);
   params_.insert(std::make_pair(key, param));
   return Success();
}

// config store and convert impls
bool configStoreInteger(const std::string& value, void* destination)
{
   try
   {
      int val = boost::lexical_cast<int>(value);
      *static_cast<int*>(destination) = val;
      return true;
   }
   catch (boost::bad_lexical_cast&)
   {
      return false;
   }
}

bool configStoreUnsignedInteger(const std::string& value, void* destination)
{
   try
   {
      unsigned int val = boost::lexical_cast<unsigned int>(value);
      *static_cast<unsigned int*>(destination) = val;
      return true;
   }
   catch (boost::bad_lexical_cast&)
   {
      return false;
   }
}

bool configStoreDouble(const std::string& value, void* destination)
{
   try
   {
      double val = boost::lexical_cast<double>(value);
      *static_cast<double*>(destination) = val;
      return true;
   }
   catch (boost::bad_lexical_cast&)
   {
      return false;
   }
}

bool configStoreBool(const std::string& value, void* destination)
{
   try
   {
      bool val = boost::lexical_cast<bool>(value);
      *static_cast<bool*>(destination) = val;
      return true;
   }
   catch (boost::bad_lexical_cast&)
   {
      return false;
   }
}

bool configStoreString(const std::string& value, void* destination)
{
   *static_cast<std::string*>(destination) = value;
   return true;
}

bool configStoreStringSet(const std::string& value, void* destination)
{
   std::vector<std::string> values;
   boost::algorithm::split(values, value, boost::is_any_of(","));
   BOOST_FOREACH(const std::string& val, values)
   {
      std::string group = string_utils::trimWhitespace(val);
      static_cast<std::set<std::string>* >(destination)->insert(group);
   }

   return true;
}

// register config conversion functions to their type
ADD_CONFIG_CONVERTER(int, configStoreInteger)
ADD_CONFIG_CONVERTER(unsigned int, configStoreUnsignedInteger)
ADD_CONFIG_CONVERTER(double, configStoreDouble)
ADD_CONFIG_CONVERTER(bool, configStoreBool)
ADD_CONFIG_CONVERTER(std::string, configStoreString)
ADD_CONFIG_CONVERTER(std::set<std::string>, configStoreStringSet)

} // namespace spawner
} // namespace rstudio
