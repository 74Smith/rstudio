/*
 * ConfigParams.hpp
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

#ifndef LAUNCHER_CONFIG_PARAMS_HPP
#define LAUNCHER_CONFIG_PARAMS_HPP

#include <map>
#include <set>
#include <string>
#include <vector>

#include <boost/function.hpp>

#include <shared_core/Error.hpp>

namespace rstudio {
namespace job_launcher {

// config store and convert function definition
// these parse the incoming string value from the config and store
// and convert and store the result at the specified destination
typedef boost::function<bool(const std::string& value, void* destination)> ConfigStoreFunc;

// stores data about a single config param/field within a section
class ConfigParam
{
public:
   ConfigParam(
      const std::string& key, const std::string& desc, bool required, void* storeTo, ConfigStoreFunc storeFunc) :
       key_(key), desc_(desc), required_(required), storeTo_(storeTo), storeFunc_(storeFunc), set_(false)
   {
   }

   core::Error set(const std::string& value);

private:
   friend class ConfigParams;
   std::string key_;
   std::string desc_;
   bool required_;
   void* storeTo_;
   ConfigStoreFunc storeFunc_;
   bool set_;
};

// stores a grouping of ConfigParam objects, such as by use of a configuration section
class ConfigParams
{
public:
   template <typename T>
   core::Error addConfigParam(const std::string& key, T* outParam, const std::string& desc, const T& defaultValue);
   template <typename T> core::Error addConfigParam(const std::string& key, T* outParam, const std::string& desc);

   core::Error set(const std::string& key, const std::string& value);

   std::set<std::string> unsetRequiredParams() const;

   bool hasParam(const std::string& key) const { return params_.find(key) != params_.end(); }

private:
   typedef std::map<std::string, ConfigParam> ParamMap;
   typedef ParamMap::value_type ParamMapValue;
   ParamMap params_;

   core::Error addConfigParam(
      const std::string&, const std::string& desc, bool required, void* outParam, ConfigStoreFunc storeFunc);
};

#define ADD_CONFIG_CONVERTER(TYPE, FUNC)                                                                               \
   template <>                                                                                                         \
   core::Error ConfigParams::addConfigParam<TYPE>(                                                                     \
      const std::string& key, TYPE* outParam, const std::string& desc, const TYPE& defaultValue)                       \
   {                                                                                                                   \
      *outParam = defaultValue;                                                                                        \
      return addConfigParam(key, desc, false, (void*) outParam, FUNC);                                                 \
   }                                                                                                                   \
                                                                                                                       \
   template <>                                                                                                         \
   core::Error ConfigParams::addConfigParam<TYPE>(const std::string& key, TYPE* outParam, const std::string& desc)     \
   {                                                                                                                   \
      return addConfigParam(key, desc, true, (void*) outParam, FUNC);                                                  \
   }

// default type converters
bool configStoreInteger(const std::string& value, void* destination);
bool configStoreUnsignedInteger(const std::string& value, void* destination);
bool configStoreDouble(const std::string& value, void* destination);
bool configStoreBool(const std::string& value, void* destination);
bool configStoreString(const std::string& value, void* destination);
bool configStoreStringSet(const std::string& value, void* destination);

} // namespace job_launcher
} // namespace rstudio

#endif
