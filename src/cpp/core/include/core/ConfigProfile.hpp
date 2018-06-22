/*
 * ConfigProfile.hpp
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

#ifndef CORE_CONFIG_PROFILE_HPP
#define CORE_CONFIG_PROFILE_HPP

#include <map>

#include <boost/any.hpp>
#include <boost/lexical_cast.hpp>

#include <core/Error.hpp>

namespace rstudio {
namespace core {

// used to define configuration profiles in ini format with hierarchical sections
// see unit tests for example
class ConfigProfile
{
public:
   template <typename T>
   void addParams(const std::string& name,
                  const T& defaultValue)
   {
      defaultValues_[name] = defaultValue;
   }

   template <typename T, typename ... Params>
   void addParams(const std::string& name,
                  const T& defaultValue,
                  Params... params)
   {
      addParams(name, defaultValue);
      addParams(params...);
   }

   void addSections(uint32_t level,
                    const std::string& name)
   {
      sections_[level] = name;
   }

   // add sections, keyed by 0-based level index and the name of the section
   // which should be the prefix in the section header
   // for example: [@users] would indicate the section "@" with a value of "users"
   template <typename ... Params>
   void addSections(uint32_t level,
                    const std::string& name,
                    Params... params)
   {
      addSections(level, name);
      addSections(params...);
   }

   core::Error load(const core::FilePath& filePath);

   core::Error parseString(const std::string& profileStr);

   // gets a param's value given the level values for each level
   // these should be passed in increasing order (i.e. 0, 1, 2, ... n)
   // see unit tests for more examples
   template <typename T, typename ... Params>
   core::Error getParam(const std::string& paramName,
                        T* pValue,
                        uint32_t level,
                        const std::string& levelValue,
                        Params... params) const
   {
      DefaultParamValuesMap::const_iterator defaultValuesIter = defaultValues_.find(paramName);
      if (defaultValuesIter == defaultValues_.end())
      {
         return systemError(boost::system::errc::invalid_argument,
                            "Parameter not found",
                            ERROR_LOCATION);
      }

      return getParamImpl(paramName, pValue, level, level, levelValue, params...);
   }


private:
   typedef std::map<std::string, boost::any> DefaultParamValuesMap;
   DefaultParamValuesMap defaultValues_;

   std::map<uint32_t, std::string> sections_;

   typedef std::pair<uint32_t, std::string> Level;
   typedef std::map<Level, std::string> LevelValues;
   typedef std::map<std::string, LevelValues> ParamValueMap;
   ParamValueMap values_;

   template <typename T>
   Error getParamAtLevel(const std::string& paramName,
                         T* pValue,
                         uint32_t level,
                         const std::string& levelValue) const
   {
      ParamValueMap::const_iterator valuesIter = values_.find(paramName);
      if (valuesIter != values_.end())
      {
         const LevelValues& values = valuesIter->second;

         Level lev = {level, levelValue};
         LevelValues::const_iterator levelIter = values.find(lev);
         if (levelIter != values.end())
         {
            try
            {
               *pValue = boost::lexical_cast<T>(levelIter->second);
            }
            catch (const boost::bad_lexical_cast& err)
            {
               return systemError(boost::system::errc::invalid_argument,
                                  "Invalid type requested for param " + paramName,
                                  ERROR_LOCATION);
            }
         }
      }
      else
      {
         DefaultParamValuesMap::const_iterator defaultValuesIter = defaultValues_.find(paramName);
         if (defaultValuesIter != defaultValues_.end())
         {
            try
            {
               *pValue = boost::any_cast<T>(defaultValuesIter->second);
            }
            catch (const boost::bad_any_cast& err)
            {
               return systemError(boost::system::errc::invalid_argument,
                                  "Invalid type requested for param " + paramName,
                                  ERROR_LOCATION);
            }
         }
      }

      return Success();
   }

   template <typename T>
   Error getParamImpl(const std::string& paramName,
                      T* pValue,
                      uint32_t highestLevel) const
   {
      // base case - no more levels to go
      return Success();
   }

   template <typename T, typename ... Params>
   Error getParamImpl(const std::string& paramName,
                      T* pValue,
                      uint32_t highestLevel,
                      uint32_t level,
                      const std::string& levelValue,
                      Params... params) const
   {
      if (highestLevel > level)
         return Success();

      // ensure we override the param value based on ascending level
      // this works regardless of whether or not the caller specified the level values
      // in ascending order due to "remembering" the highest level
      uint32_t maxLevel = level;
      Error error = getParamAtLevel(paramName, pValue, level, levelValue);
      if (error)
         return error;

      return getParamImpl(paramName, pValue, maxLevel, params...);
   }
};

} // namespace core
} // namespace rstudio

#endif // CORE_CONFIG_PROFILE_HPP
