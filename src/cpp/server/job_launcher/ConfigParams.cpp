/*
 * ConfigParams.cpp
 *
 * Copyright (C) 2021 by Posit Software, PBC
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

#include "ConfigConstants.hpp"
#include "ConfigParams.hpp"

#include <boost/algorithm/string.hpp>
#include <boost/foreach.hpp>

#include <core/StringUtils.hpp>
#include <shared_core/Error.hpp>
#include <shared_core/SafeConvert.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace job_launcher {

Error ConfigParam::set(const std::string& value)
{
   if (!storeFunc_(value, storeTo_))
   {
      return systemError(boost::system::errc::invalid_argument,
                         "Configuration value for key '" + key_ + "' in " kConfigFile " is invalid. Value: " + value,
                         ERROR_LOCATION);
   }

   set_ = true;
   return Success();
}

Error ConfigParams::set(const std::string& key, const std::string& value)
{
   std::map<std::string, ConfigParam>::iterator iter = params_.find(key);
   if (iter == params_.end())
   {
      return systemError(boost::system::errc::invalid_argument,
                         "Unknown parameter '" + key + "' in " kConfigFile ". Please remove it",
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

Error ConfigParams::addConfigParam(
   const std::string& key, const std::string& desc, bool required, void* outParam, ConfigStoreFunc storeFunc)
{
   ConfigParam param(key, desc, required, outParam, storeFunc);
   params_.insert(std::make_pair(key, param));
   return Success();
}

// config store and convert impls
bool configStoreInteger(const std::string& value, void* destination)
{
   boost::optional<int> val = safe_convert::stringTo<int>(value);
   if (!val)
      return false;

   *static_cast<int*>(destination) = val.get();
   return true;
}

bool configStoreUnsignedInteger(const std::string& value, void* destination)
{
   boost::optional<unsigned int> val = safe_convert::stringTo<unsigned int>(value);
   if (!val)
      return false;

   *static_cast<unsigned int*>(destination) = val.get();
   return true;
}

bool configStoreFloat(const std::string& value, void* destination)
{
   boost::optional<float> val = safe_convert::stringTo<float>(value);
   if (!val)
      return false;

   *static_cast<float*>(destination) = val.get();
   return true;
}

bool configStoreDouble(const std::string& value, void* destination)
{
   boost::optional<double> val = safe_convert::stringTo<double>(value);
   if (!val)
      return false;

   *static_cast<double*>(destination) = val.get();
   return true;
}

bool configStoreBool(const std::string& value, void* destination)
{
   boost::optional<bool> val = safe_convert::stringTo<bool>(value);
   if (!val)
      return false;

   *static_cast<bool*>(destination) = val.get();
   return true;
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
      static_cast<std::set<std::string>*>(destination)->insert(group);
   }

   return true;
}

// register config conversion functions to their type
ADD_CONFIG_CONVERTER(int, configStoreInteger)
ADD_CONFIG_CONVERTER(unsigned int, configStoreUnsignedInteger)
ADD_CONFIG_CONVERTER(float, configStoreFloat)
ADD_CONFIG_CONVERTER(double, configStoreDouble)
ADD_CONFIG_CONVERTER(bool, configStoreBool)
ADD_CONFIG_CONVERTER(std::string, configStoreString)
ADD_CONFIG_CONVERTER(std::set<std::string>, configStoreStringSet)

} // namespace job_launcher
} // namespace rstudio
