/*
 * RapidJsonTests.cpp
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

#include <iostream>
#include <tests/TestThat.hpp>

#include <core/json/JsonRpc.hpp>
#include <core/json/RapidJson.hpp>

namespace rstudio {
namespace core {
namespace tests {

namespace json = rapid_json;

TEST_CASE("RapidJson")
{
   SECTION("rapidjson library test")
   {
      rapidjson::Document doc;
      rapidjson::Value value(rapidjson::kObjectType);

      value.AddMember("a", rapidjson::Value("Hello"), doc.GetAllocator());
      value.AddMember("b", rapidjson::Value("world"), doc.GetAllocator());
      value.AddMember("c", rapidjson::Value(25), doc.GetAllocator());

      rapidjson::Value array(rapidjson::kArrayType);
      array.PushBack(1, doc.GetAllocator());
      array.PushBack(2, doc.GetAllocator());
      array.PushBack(3, doc.GetAllocator());

      value.AddMember("d", array, doc.GetAllocator());

      rapidjson::Value innerObj(rapidjson::kObjectType);
      innerObj.AddMember("a", rapidjson::Value("Inner hello"), doc.GetAllocator());

      value.AddMember("e", innerObj, doc.GetAllocator());

      std::string expected = "{\"a\":\"Hello\",\"b\":\"world\",\"c\":25,\"d\":[1,2,3],\"e\":{\"a\":\"Inner hello\"}}";
      std::string serialized = json::write(json::Value(value));
      REQUIRE(serialized == expected);
    }

   SECTION("Can construct simple json object")
   {
      json::Object obj;

      obj["a"] = "Hello";
      REQUIRE(strcmp(obj["a"].get_str(), "Hello") == 0);

      obj["b"] = "world";
      REQUIRE(strcmp(obj["b"].get_str(), "world") == 0);

      obj["c"] = 25;
      REQUIRE(obj["c"].get_int() == 25);

      json::Array array;
      array.push_back(1);
      array.push_back(2);
      array.push_back(3);

      obj["d"] = array;

      int expectedNum = 1;
      for (const json::Value& val : obj["d"].get_array())
      {
         int num = val.get_int();
         REQUIRE(num == expectedNum);
         expectedNum++;
      }

      REQUIRE(obj["d"].get_array()[0] == 1);
      REQUIRE(obj["d"].get_array()[1] == 2);
      REQUIRE(obj["d"].get_array()[2] == 3);

      json::Object innerObj;
      innerObj["a"] = "Inner hello";
      obj["e"] = innerObj;

      REQUIRE(strcmp(obj["e"].get_obj()["a"].get_str(), "Inner hello") == 0);

      std::string serialized = json::write(obj);
      std::string expected = "{\"a\":\"Hello\",\"b\":\"world\",\"c\":25,\"d\":[1,2,3],\"e\":{\"a\":\"Inner hello\"}}";
      REQUIRE(serialized == expected);
   }

   SECTION("Can deserialize simple json object")
   {
      std::string json = "{\"a\":\"Hello\",\"b\":\"world\",\"c\":25,\"d\":[1,2,3],\"e\":{\"a\":\"Inner hello\"}}";

      json::Value value;
      REQUIRE(json::parse(json, &value));

      REQUIRE(value.type() == json::ObjectType);
      json::Object obj = value.get_obj();

      REQUIRE(obj["a"].type() == json::StringType);
      REQUIRE(strcmp(obj["a"].get_str(), "Hello") == 0);

      REQUIRE(obj["b"].type() == json::StringType);
      REQUIRE(strcmp(obj["b"].get_str(), "world") == 0);

      REQUIRE(obj["c"].type() == json::NumberType);
      REQUIRE(obj["c"].get_int() == 25);

      REQUIRE(obj["d"].type() == json::ArrayType);
      json::Array array = obj["d"].get_array();
      REQUIRE(array[0] == 1);
      REQUIRE(array[1] == 2);
      REQUIRE(array[2] == 3);

      REQUIRE(obj["e"].type() == json::ObjectType);
      json::Object innerObj = obj["e"].get_obj();
      REQUIRE(innerObj["a"].type() == json::StringType);
      REQUIRE(strcmp(innerObj["a"].get_str(), "Inner hello") == 0);
   }
}

} // end namespace tests
} // end namespace core
} // end namespace rstudio
