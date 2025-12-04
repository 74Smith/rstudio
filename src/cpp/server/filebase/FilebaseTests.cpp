/*
 * FilebaseTests.cpp
 *
 * Copyright (C) 2022 by Posit Software, PBC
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

#include <iostream>
#include <string>
#include <map>
#include <vector>
#include <sstream>

#include <boost/bind/bind.hpp>
#include <boost/make_shared.hpp>
#include <boost/function.hpp>
#include <boost/shared_ptr.hpp>

#include <gtest/gtest.h>

#include <shared_core/json/Json.hpp>
#include <shared_core/Error.hpp>

// Include FilebaseNode.hpp first as it already includes the other headers we need
#include "FilebaseNode.hpp"
#include "Filebase.hpp"

using namespace boost::placeholders;

namespace rstudio {
namespace server {
namespace filebase {

// Import relevant classes and types
using rstudio::filebase::Filebase;
using rstudio::filebase::FilebaseEventListener;
using rstudio::filebase::EventType;
using rstudio::filebase::Value;
using rstudio::filebase::ChildAdded;
using rstudio::filebase::ChildChanged;
using rstudio::filebase::ChildRemoved;

// Test helper class
class testListener
{
public:
   testListener(): fired(0)
   {
   }
   void onEvent(const std::string& keyName, core::json::Value snapshot)
   {
      key = keyName;
      fired++;
      val = snapshot;
   }

   unsigned fired;
   std::string key;
   core::json::Value val;
};

// File fully converted to Google Test format


TEST(FilebaseTest, SimpleValueCanBeSet)
{
   Filebase base;
   base.setValue("root/v1", core::json::Value("1"));
   EXPECT_EQ(base.get("root/v1").getString(), "1");
}


TEST(FilebaseTest, LongPathsAreSupported)
{
   Filebase base;
   base.setValue("root/child/and/another/child/v2", core::json::Value("2"));
   EXPECT_EQ(base.get("root/child/and/another/child/v2").getString(), "2");
}


TEST(FilebaseTest, SimpleValuesCanBeRemoved)
{
   Filebase base;
   base.setValue("root/a/a", core::json::Value("A"));
   base.setValue("root/a/b", core::json::Value("B"));
   base.setValue("root/c", core::json::Value("C"));
   EXPECT_EQ(base.get("root/a/b").getString(), "B");
   base.remove("root/a");
   EXPECT_TRUE(base.get("root/a/b").isNull());
   EXPECT_EQ(base.get("root/c").getString(), "C");
}


TEST(FilebaseTest, ComplexValuesCanBeRetrieved)
{
   Filebase base;
   core::json::Object complex;
   complex["a"] = "A";
   complex["b"] = false;
   complex["c"] = 15;
   base.setValue("root/complex", complex);

   EXPECT_EQ(base.get("root/complex/a").getString(), "A");
   EXPECT_EQ(base.get("root/complex/b").getBool(), false);
   EXPECT_EQ(base.get("root/complex/c").getInt(), 15);
}


TEST(FilebaseTest, DataSnapshotsWork)
{
   Filebase base;

   // create a simple heirarchy
   base.setValue("root/v1", core::json::Value("1"));
   base.setValue("root/v2", core::json::Value("2"));
   base.setValue("root/v3/v4", core::json::Value("34"));

   // take a snapshot from the root
   core::json::Value data = base.get("root");
   std::ostringstream ss;
   data.write(ss);

   // verify that the snapshot is represented correctly in json
   EXPECT_EQ(ss.str(), "{\"v1\":\"1\",\"v2\":\"2\",\"v3\":{\"v4\":\"34\"}}");
}


TEST(FilebaseTest, ValueSnapshotsOnlyIncludeRequestedChildren)
{
   Filebase base;

   base.setValue("root/v1", core::json::Value("1"));
   base.setValue("root/v2", core::json::Value("2"));
   base.setValue("root/v3", core::json::Value("3"));

   testListener listener;
   boost::function<void(const std::string&, core::json::Value)> listenFn =
         boost::bind(&testListener::onEvent, &listener, _1, _2);
   base.addEventListener("root", false, 
         boost::make_shared<FilebaseEventListener>(
            listenFn, "", "v2", Value, false));

   EXPECT_EQ(listener.fired, 1U);

   core::json::Value data = listener.val;
   std::ostringstream ss;
   data.write(ss);

   EXPECT_EQ(ss.str(), "{\"v2\":\"2\",\"v3\":\"3\"}");
}


TEST(FilebaseTest, ChildAddedEventsAreFired)
{
   Filebase base;
   base.setValue("root/v1", core::json::Value("1"));
   testListener listener;

   boost::function<void(const std::string&, core::json::Value)> listenFn =
         boost::bind(&testListener::onEvent, &listener, _1, _2);
   base.addEventListener("root", false, 
         boost::make_shared<FilebaseEventListener>(
            listenFn, "", "", ChildAdded, false));

   // first fire for existing data
   EXPECT_EQ(listener.fired, 1U);
   EXPECT_EQ(listener.key, "v1");
   base.setValue("root/v2", core::json::Value("2"));

   // second fire for new data
   EXPECT_EQ(listener.fired, 2U);
   EXPECT_EQ(listener.key, "v2");
}


TEST(FilebaseTest, ChildRemovedEventsAreFired)
{
   Filebase base;
   base.setValue("root/v2", core::json::Value("2"));
   base.setValue("root/v3", core::json::Value("3"));
   testListener listener;

   boost::function<void(const std::string&, core::json::Value)> listenFn =
         boost::bind(&testListener::onEvent, &listener, _1, _2);
   base.addEventListener("root", false, 
         boost::make_shared<FilebaseEventListener>(
            listenFn, "", "", ChildRemoved, false));

   EXPECT_EQ(listener.fired, 0U);
   base.remove("root/v2");
   EXPECT_EQ(listener.fired, 1U);
   base.remove("root/v3");
   EXPECT_EQ(listener.fired, 2U);
}


TEST(FilebaseTest, OneTimeEventCallbacksRunOnlyOnce)
{
   Filebase base;
   base.setValue("root/v2", core::json::Value("2"));
   base.setValue("root/v3", core::json::Value("3"));
   testListener listener;

   boost::function<void(const std::string&, core::json::Value)> listenFn =
         boost::bind(&testListener::onEvent, &listener, _1, _2);
   base.addEventListener("root", false,
         boost::make_shared<FilebaseEventListener>(
            listenFn, "", "", ChildRemoved, true));

   EXPECT_EQ(listener.fired, 0U);
   base.remove("root/v2");
   EXPECT_EQ(listener.fired, 1U);
   base.remove("root/v3");
   EXPECT_EQ(listener.fired, 1U);
}


TEST(FilebaseTest, CallbacksCanBeDeregistered)
{
   Filebase base;
   base.setValue("root/v2", core::json::Value("2"));
   base.setValue("root/v3", core::json::Value("3"));
   testListener listener;

   boost::function<void(const std::string&, core::json::Value)> listenFn =
         boost::bind(&testListener::onEvent, &listener, _1, _2);
   base.addEventListener("root", false, 
         boost::make_shared<FilebaseEventListener>(
            listenFn, "abc", "", ChildRemoved, false));

   EXPECT_EQ(listener.fired, 0U);
   base.remove("root/v2");
   EXPECT_EQ(listener.fired, 1U);

   base.removeEventListener("root", "abc");
   base.remove("root/v3");
   EXPECT_EQ(listener.fired, 1U);
}


TEST(FilebaseTest, StartQueriesReturnOnlyMatchingNodes)
{
   Filebase base;
   base.setValue("root/v1", core::json::Value("one"));
   base.setValue("root/v2", core::json::Value("two"));
   base.setValue("root/v3", core::json::Value("three"));
   base.setValue("root/v4", core::json::Value("four"));
   testListener listener;

   boost::function<void(const std::string&, core::json::Value)> listenFn =
         boost::bind(&testListener::onEvent, &listener, _1, _2);
   base.addEventListener("root", false, 
         boost::make_shared<FilebaseEventListener>(
            listenFn, "", "v3", ChildAdded, false));

   // should fire for nodes v3 and v4
   EXPECT_EQ(listener.fired, 2U);

   // should continue to fire for new data
   base.setValue("root/v5", core::json::Value("2"));
   EXPECT_EQ(listener.fired, 3U);
}


TEST(FilebaseTest, ParentsReportChangeWhenChildrenChange)
{
   Filebase base;
   base.setValue("root/foo/bar", core::json::Value("bar"));
   base.setValue("root/foo/baz", core::json::Value("baz"));
   testListener listener;

   boost::function<void(const std::string&, core::json::Value)> listenFn =
         boost::bind(&testListener::onEvent, &listener, _1, _2);
   base.addEventListener("root/foo", false,
         boost::make_shared<FilebaseEventListener>(
            listenFn, "", "", ChildChanged, false));

   // should not initially fire
   EXPECT_EQ(listener.fired, 0U);

   // change a child
   base.setValue("root/foo/baz", core::json::Value("quux"));
   EXPECT_EQ(listener.fired, 1U);
}


TEST(FilebaseTest, InitialStructuredDataPopulationSucceeds)
{
   Filebase base;
   testListener listener;

   core::json::Object bar;
   bar["baz"] = "1";
   core::json::Object root;
   root["foo"] = "2";
   root["bar"] = bar;
   base.setValue("/", root);

   boost::function<void(const std::string&, core::json::Value)> listenFn =
         boost::bind(&testListener::onEvent, &listener, _1, _2);
   base.addEventListener("/bar", false, 
         boost::make_shared<FilebaseEventListener>(
            listenFn, "", "", ChildAdded, false));

   core::json::Value data = base.get("/");
   std::ostringstream ss;
   data.write(ss);

   EXPECT_EQ(ss.str(), "{\"bar\":{\"baz\":\"1\"},\"foo\":\"2\"}");

   EXPECT_EQ(listener.fired, 1U);
   EXPECT_EQ(listener.key, "baz");
}


TEST(FilebaseTest, ValueChangeCallbacksRun)
{
   Filebase base;
   testListener listener;

   boost::function<void(const std::string&, core::json::Value)> listenFn =
         boost::bind(&testListener::onEvent, &listener, _1, _2);
   base.addEventListener("/valtest", false,
         boost::make_shared<FilebaseEventListener>(
            listenFn, "txx", "", Value, false));

   // fire for initial value
   EXPECT_EQ(listener.fired, 1U);
   EXPECT_EQ(listener.key, "valtest");

   base.setValue("/valtest", core::json::Value(false));

   EXPECT_EQ(listener.fired, 2U);
   EXPECT_EQ(listener.key, "valtest");
   EXPECT_EQ(listener.val.getBool(), false);

   base.setValue("/valtest", core::json::Value(true));

   EXPECT_EQ(listener.fired, 3U);
   EXPECT_EQ(listener.key, "valtest");
   EXPECT_EQ(listener.val.getBool(), true);
}


TEST(FilebaseTest, EventListenersReattachedAfterNodeRecreation)
{
   Filebase base;
   testListener listener;

   boost::function<void(const std::string&, core::json::Value)> listenFn =
         boost::bind(&testListener::onEvent, &listener, _1, _2);
   base.addEventListener("/val/testval", false,
         boost::make_shared<FilebaseEventListener>(
            listenFn, "", "", Value, false));

   // fire for initial value
   EXPECT_EQ(listener.fired, 1U);
   EXPECT_EQ(listener.key, "testval");

   // set value and verify listener fires
   base.setValue("/val/testval", core::json::Value(true));
   EXPECT_EQ(listener.fired, 2U);
   EXPECT_EQ(listener.key, "testval");

   // remove the node
   base.remove("/val");

   // set value again and verify that it it's fired again
   base.setValue("/val/testval", core::json::Value(false));
   EXPECT_EQ(listener.fired, 3U);
   EXPECT_EQ(listener.key, "testval");
}

} // namespace filebase
} // namespace server
} // namespace rstudio