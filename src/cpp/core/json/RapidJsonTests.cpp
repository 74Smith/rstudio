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

#include <core/json/RapidJsonRpc.hpp>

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

   SECTION("rapidjson array of objects")
   {
      rapidjson::Document doc;
      rapidjson::Value value(rapidjson::kArrayType);

      rapidjson::Value obj1(rapidjson::kObjectType);
      obj1.AddMember("1", rapidjson::Value("obj1"), doc.GetAllocator());
      obj1.AddMember("2", rapidjson::Value(1), doc.GetAllocator());

      rapidjson::Value obj2(rapidjson::kObjectType);
      obj2.AddMember("1", rapidjson::Value("obj2"), doc.GetAllocator());
      obj2.AddMember("2", rapidjson::Value(2), doc.GetAllocator());

      value.PushBack(obj1, doc.GetAllocator());
      value.PushBack(obj2, doc.GetAllocator());

      std::string expected = "[{\"1\":\"obj1\",\"2\":1},{\"1\":\"obj2\",\"2\":2}]";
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

      REQUIRE(obj["d"].get_array()[0].get_int() == 1);
      REQUIRE(obj["d"].get_array()[1].get_int() == 2);
      REQUIRE(obj["d"].get_array()[2].get_int() == 3);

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
      REQUIRE(array[0].get_int() == 1);
      REQUIRE(array[1].get_int() == 2);
      REQUIRE(array[2].get_int() == 3);

      REQUIRE(obj["e"].type() == json::ObjectType);
      json::Object innerObj = obj["e"].get_obj();
      REQUIRE(innerObj["a"].type() == json::StringType);
      REQUIRE(strcmp(innerObj["a"].get_str(), "Inner hello") == 0);
   }

   SECTION("Can nest objects within arrays")
   {
      json::Array array;

      json::Object obj1;
      obj1["1"] = "obj1";
      obj1["2"] = 1;

      json::Object obj2;
      obj2["1"] = "obj2";
      obj2["2"] = 2;

      array.push_back(obj1);
      array.push_back(obj2);

      REQUIRE(strcmp(array[0].get_obj()["1"].get_str(), "obj1") == 0);
      REQUIRE(array[0].get_obj()["2"].get_int() == 1);
      REQUIRE(strcmp(array[1].get_obj()["1"].get_str(), "obj2") == 0);
      REQUIRE(array[1].get_obj()["2"].get_int() == 2);
   }

   SECTION("Can serialize / deserialize complex json object with helpers")
   {
      json::Object object;
      object["a"] = true;
      object["b"] = false;
      object["c"] = 1000;
      object["d"] = uint64_t(18446744073709550615);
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

      std::string json = json::write(object);

      json::Value value;
      REQUIRE(json::parse(json, &value));
      REQUIRE(value.type() == json::ObjectType);

      json::Object deserializedObject = value.get_obj();

      bool a, b;
      int c;
      uint64_t d;
      double e;
      std::string f;
      json::Array g, h;
      json::Object i;

      Error error = json::readObject(deserializedObject,
                                     "a", &a,
                                     "b", &b,
                                     "c", &c,
                                     "d", &d,
                                     "e", &e,
                                     "f", &f,
                                     "g", &g,
                                     "h", &h,
                                     "i", &i);
      REQUIRE_FALSE(error);
      REQUIRE(a);
      REQUIRE_FALSE(b);
      REQUIRE(c == 1000);
      REQUIRE(d == uint64_t(18446744073709550615));
      REQUIRE(e == Approx(246.9));
      REQUIRE(f == "Hello world");

      REQUIRE(g[0].get_int() == 100);
      REQUIRE(g[1].get_int() == 200);
      REQUIRE(g[2].get_int() == 300);

      int g1, g2, g3;
      error = json::readParams(g, &g1, &g2, &g3);
      REQUIRE_FALSE(error);
      REQUIRE(g1 == 100);
      REQUIRE(g2 == 200);
      REQUIRE(g3 == 300);

      json::Object h1, h2;
      error = json::readParams(h, &h1, &h2);
      REQUIRE_FALSE(error);

      std::string a1;
      int a2;
      error = json::readObject(h1,
                               "a1", &a1,
                               "a2", &a2);
      REQUIRE_FALSE(error);
      REQUIRE(a1 == "a1");
      REQUIRE(a2 == 1);

      std::string b1;
      int b2;
      error = json::readObject(h2,
                               "b1", &b1,
                               "b2", &b2);
      REQUIRE_FALSE(error);
      REQUIRE(b1 == "b1");
      REQUIRE(b2 == 2);

      double nestedValue;
      json::Object innerObj;

      error = json::readObject(i,
                               "nestedValue", &nestedValue,
                               "inner", &innerObj);
      REQUIRE_FALSE(error);
      REQUIRE(nestedValue == Approx(9876.324));

      std::string innerA;
      json::Array innerB;
      int innerC;

      error = json::readObject(innerObj,
                               "a", &innerA,
                               "b", &innerB,
                               "c", &innerC);

      REQUIRE_FALSE(error);
      REQUIRE(innerA == "Inner object a");
      REQUIRE(innerB.size() == 3);
      REQUIRE(innerB[0].get_int() == 1);
      REQUIRE(innerB[1].get_int() == 5);
      REQUIRE(innerB[2].get_int() == 6);
      REQUIRE(innerC == 3);
   }
}

} // end namespace tests
} // end namespace core
} // end namespace rstudio
