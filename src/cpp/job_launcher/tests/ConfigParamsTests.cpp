/*
 * ConfigParamsTests.cpp
 *
 * Copyright (C) 2017-18 by RStudio, Inc.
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

#include <limits>
#include <set>

#include <launcher/ConfigParams.hpp>
#include <tests/TestThat.hpp>

namespace rstudio {
namespace job_launcher {

struct CustomType
{
   std::string data;
};

bool configStoreCustomType(const std::string& value, void* destination)
{
   size_t pos = value.find("Custom Type=");
   if (pos == std::string::npos) return false;

   static_cast<CustomType*>(destination)->data = value.substr(pos + 12);
   return true;
}

ADD_CONFIG_CONVERTER(CustomType, configStoreCustomType)

test_context("ConfigParamsTests")
{
   test_that("Built-in types parse and store correctly")
   {
      std::string strParam = "";
      int intParam = 0;
      double doubleParam = 0.0;
      bool boolParam = false;
      std::set<std::string> stringSetParam;

      ConfigParams params;
      params.addConfigParam<std::string>("key1", &strParam, "Dummy");
      params.addConfigParam<int>("key2", &intParam, "Dummy");
      params.addConfigParam<double>("key3", &doubleParam, "Dummy");
      params.addConfigParam<bool>("key4", &boolParam, "Dummy");
      params.addConfigParam<std::set<std::string> >("key5", &stringSetParam, "Dummy");

      params.set("key1", "Hello world");
      params.set("key2", "100");
      params.set("key3", "500.25");
      params.set("key4", "1");
      params.set("key5", "one,two,three");

      CHECK(strParam == "Hello world");
      CHECK(intParam == 100);
      CHECK(doubleParam == Approx(500.25));
      CHECK(boolParam == true);
      CHECK(stringSetParam.size() == 3);
      CHECK(stringSetParam.count("one") == 1);
      CHECK(stringSetParam.count("two") == 1);
      CHECK(stringSetParam.count("three") == 1);
   }

   test_that("Missing required parameters are accounted for")
   {
      std::string strParam = "";
      std::string strParamWithDefault;
      int intParam = 0;
      double doubleParam = 0.0;
      bool boolParam = false;
      std::set<std::string> stringSetParam;

      ConfigParams params;
      params.addConfigParam<std::string>("key1", &strParam, "Dummy");
      params.addConfigParam<int>("key2", &intParam, "Dummy");
      params.addConfigParam<double>("key3", &doubleParam, "Dummy");
      params.addConfigParam<bool>("key4", &boolParam, "Dummy");
      params.addConfigParam<std::set<std::string> >("key5", &stringSetParam, "Dummy");
      params.addConfigParam<std::string>("key6", &strParamWithDefault, "Dummy", "Default Value");

      params.set("key1", "Hello world");
      params.set("key2", "100");
      params.set("key3", "500.25");

      std::set<std::string> missingParams = params.unsetRequiredParams();
      CHECK(missingParams.count("key1") == 0);
      CHECK(missingParams.count("key2") == 0);
      CHECK(missingParams.count("key3") == 0);
      CHECK(missingParams.count("key4") == 1);
      CHECK(missingParams.count("key5") == 1);
      CHECK(missingParams.count("key6") == 0);
   }

   test_that("Defaults for built-in types work correctly")
   {
      std::string strParam;
      int intParam = 0;
      unsigned int uintParam = 0;
      double doubleParam = 0.0;
      bool boolParam = false;
      std::set<std::string> stringSetParam;
      std::set<std::string> defaultSet;
      defaultSet.insert("Only one element");

      ConfigParams params;
      params.addConfigParam<std::string>("key1", &strParam, "Dummy", "Default Value");
      params.addConfigParam<int>("key2", &intParam, "Dummy", 100);
      params.addConfigParam<unsigned int>("key3", &uintParam, "Dummy", std::numeric_limits<unsigned int>::max() - 5);
      params.addConfigParam<double>("key4", &doubleParam, "Dummy", 500.25);
      params.addConfigParam<bool>("key5", &boolParam, "Dummy", true);
      params.addConfigParam<std::set<std::string> >("key6", &stringSetParam, "Dummy", defaultSet);

      std::set<std::string> missingParams = params.unsetRequiredParams();
      CHECK(missingParams.size() == 0);
      CHECK(strParam == "Default Value");
      CHECK(intParam == 100);
      CHECK(uintParam == std::numeric_limits<unsigned int>::max() - 5);
      CHECK(boolParam == true);
      CHECK(stringSetParam.size() == 1);
      CHECK(stringSetParam.count("Only one element") == 1);
   }

   test_that("Custom types convert and store correctly")
   {
      CustomType ct, ct2;
      ConfigParams params;
      params.addConfigParam<CustomType>("key1", &ct, "Dummy");
      params.addConfigParam<CustomType>("key2", &ct2, "Dummy");

      params.set("key1", "Custom Type=Hello world");
      params.set("key2", "Custom Type=This is the second custom type");

      CHECK(ct.data == "Hello world");
      CHECK(ct2.data == "This is the second custom type");
   }
}

} // namespace job_launcher
} // namespace rstudio
