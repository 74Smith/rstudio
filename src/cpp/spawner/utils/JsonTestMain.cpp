/*
 * JsonTestMain.cpp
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

#include <boost/date_time.hpp>

#include <core/DateTime.hpp>
#include <core/FileSerializer.hpp>
#include <core/json/Json.hpp>
#include <core/SafeConvert.hpp>
#include <core/system/PosixSystem.hpp>

#include <core/json/JsonRpc.hpp>
#include <core/json/RapidJsonRpc.hpp>

using namespace rapidjson;
using namespace rstudio::core;
using namespace system;

void time(const std::string& name, const boost::function<void(void)>& action)
{
   boost::posix_time::ptime start = boost::posix_time::microsec_clock::universal_time();
   action();
   boost::posix_time::time_duration duration = boost::posix_time::microsec_clock::universal_time() - start;
   std::cout << name << ": " << date_time::format(duration, "%f") << std::endl;
}

void readFile(const std::string& fileName,
              std::string* pContents)
{
   Error error = readStringFromFile(FilePath(fileName), pContents);
   if (error)
   {
      LOG_ERROR(error);
      exit(EXIT_FAILURE);
   }
}

void objectCreationTest(size_t iterCount, char** args)
{
   time("rapidjson", [&]()
   {
      for (size_t i = 0; i < iterCount; ++i)
      {
         rapid_json::Object object;
         object["a"] = true;
         object["b"] = false;
         object["c"] = 1000;
         object["d"] = 18446744073709550615U;
         object["e"] = 246.9;
         object["f"] = std::string("Hello world");

         rapid_json::Array simpleArray;
         simpleArray.push_back(100);
         simpleArray.push_back(200);
         simpleArray.push_back(300);
         object["g"] = simpleArray;

         rapid_json::Array objectArray;

         rapid_json::Object obj1;
         obj1["a1"] = "a1";
         obj1["a2"] = 1;

         rapid_json::Object obj2;
         obj2["b1"] = "b1";
         obj2["b2"] = 2;

         objectArray.push_back(obj1);
         objectArray.push_back(obj2);

         object["h"] = objectArray;

         rapid_json::Object obj3;
         obj3["nestedValue"] = 9876.324;
         rapid_json::Object obj4;
         obj4["a"] = "Inner object a";
         rapid_json::Array innerArray;
         innerArray.push_back(1);
         innerArray.push_back(5);
         innerArray.push_back(6);
         obj4["b"] = innerArray;
         obj4["c"] = 3;
         obj3["inner"] = obj4;
         object["i"] = obj3;
      }
   });

   time("jsonspirit", [&]()
   {
      for (size_t i = 0; i < iterCount; ++i)
      {
         json::Object object;
         object["a"] = true;
         object["b"] = false;
         object["c"] = 1000;
         object["d"] = 18446744073709550615U;
         object["e"] = 246.9;
         object["f"] = std::string("Hello world");

         json::Array simpleArray;
         simpleArray.push_back(100);
         simpleArray.push_back(200);
         simpleArray.push_back(300);
         object["g"] = simpleArray;

         json::Array objectArray;

         json::Object obj1;
         obj1["a1"] = "a1";
         obj1["a2"] = 1;

         json::Object obj2;
         obj2["b1"] = "b1";
         obj2["b2"] = 2;

         objectArray.push_back(obj1);
         objectArray.push_back(obj2);

         object["h"] = objectArray;

         json::Object obj3;
         obj3["nestedValue"] = 9876.324;
         json::Object obj4;
         obj4["a"] = "Inner object a";
         json::Array innerArray;
         innerArray.push_back(1);
         innerArray.push_back(5);
         innerArray.push_back(6);
         obj4["b"] = innerArray;
         obj4["c"] = 3;
         obj3["inner"] = obj4;
         object["i"] = obj3;
      }
   });
}

void readWriteTest(size_t iterCount, char** args)
{
   std::string json;
   readFile(args[0], &json);

   time("rapidjson", [&]()
   {
      for (size_t i = 0; i < iterCount; ++i)
      {
         rapid_json::Value value;
         rapid_json::parse(json, &value);

         std::string serialized = rapid_json::write(value);
      }
   });

   time("jsonspirit", [&]()
   {
      for (size_t i = 0; i < iterCount; ++i)
      {
         json::Value value;
         json::parse(json, &value);

         std::string serialized = json::write(value);
      }
   });
}

void readTest(size_t iterCount, char** args)
{
   std::string json;
   readFile(args[0], &json);

   time("rapidjson", [&]()
   {
      for (size_t i = 0; i < iterCount; ++i)
      {
         rapid_json::Value value;
         rapid_json::parse(json, &value);
      }
   });

   time("jsonspirit", [&]()
   {
      for (size_t i = 0; i < iterCount; ++i)
      {
         json::Value value;
         json::parse(json, &value);
      }
   });
}

void writeTest(size_t iterCount, char** args)
{
   std::string json;
   readFile(args[0], &json);

   rapid_json::Value rapidValue;
   rapid_json::parse(json, &rapidValue);

   time("rapidjson", [&]()
   {
      for (size_t i = 0; i < iterCount; ++i)
      {
         std::string serialized = rapid_json::write(rapidValue);
      }
   });

   json::Value value;
   json::parse(json, &value);

   time("jsonspirit", [&]()
   {
      for (size_t i = 0; i < iterCount; ++i)
      {
         std::string serialized = json::write(value);
      }
   });
}

void printUsage()
{
   std::cerr << "Usage: json-test [iteration count] [test name] [test args...]" << std::endl;
}

int main(int argc, char** argv)
{
   initializeStderrLog("json-test", kLogLevelInfo);

   if (argc < 3)
   {
      printUsage();
      return EXIT_FAILURE;
   }

   std::string testType = argv[1];
   size_t iterCount = safe_convert::stringTo(argv[2], 1);
   char** testArgs = argv + 3;

   if (testType == "write")
   {
      writeTest(iterCount, testArgs);
   }
   else if (testType == "read")
   {
      readTest(iterCount, testArgs);
   }
   else if (testType == "read-write")
   {
      readWriteTest(iterCount, testArgs);
   }
   else if (testType == "object-creation")
   {
      objectCreationTest(iterCount, testArgs);
   }

   return EXIT_SUCCESS;
}
