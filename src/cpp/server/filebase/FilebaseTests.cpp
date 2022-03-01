/*
 * FilebaseTests.cpp
 *
 * Copyright (C) 2022 by RStudio, PBC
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

#include <boost/bind/bind.hpp>
#include <boost/make_shared.hpp>
#include <boost/function.hpp>

#include <tests/TestThat.hpp>

#include "FilebaseNode.hpp"
#include "Filebase.hpp"

using namespace boost::placeholders;

namespace rstudio {
namespace filebase {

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

test_context("data")
{
   test_that("a simple value can be set")
   {
      Filebase base;
      base.setValue("root/v1", core::json::Value("1"));
      expect_true(base.get("root/v1").getString() == "1");
   }

   test_that("long paths are supported")
   {
      Filebase base;
      base.setValue("root/child/and/another/child/v2", core::json::Value("2"));
      expect_true(base.get("root/child/and/another/child/v2").getString() == "2");
   }

   test_that("simple values can be removed")
   {
      Filebase base;
      base.setValue("root/a/a", core::json::Value("A"));
      base.setValue("root/a/b", core::json::Value("B"));
      base.setValue("root/c", core::json::Value("C"));
      expect_true(base.get("root/a/b").getString() == "B");
      base.remove("root/a");
      expect_true(base.get("root/a/b").isNull());
      expect_true(base.get("root/c").getString() == "C");
   }

   test_that("complex values can be retrieved")
   {
      Filebase base;
      core::json::Object complex;
      complex["a"] = "A";
      complex["b"] = false;
      complex["c"] = 15;
      base.setValue("root/complex", complex);

      expect_true(base.get("root/complex/a").getString() == "A");
      expect_true(base.get("root/complex/b").getBool() == false);
      expect_true(base.get("root/complex/c").getInt() == 15);
   }

   test_that("data snapshots work")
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
      expect_true(ss.str() ==
                  "{\"v1\":\"1\",\"v2\":\"2\",\"v3\":{\"v4\":\"34\"}}");

   }

   test_that("value snapshots only include requested children")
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

      expect_true(listener.fired == 1);

      core::json::Value data = listener.val;
      std::ostringstream ss;
      data.write(ss);

      expect_true(ss.str() ==
                  "{\"v2\":\"2\",\"v3\":\"3\"}");
   }

   test_that("child_added events are fired")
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
      expect_true(listener.fired == 1);
      expect_true(listener.key == "v1");
      base.setValue("root/v2", core::json::Value("2"));

      // second fire for new data
      expect_true(listener.fired == 2);
      expect_true(listener.key == "v2");
   }

   test_that("child_removed events are fired")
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

      expect_true(listener.fired == 0);
      base.remove("root/v2");
      expect_true(listener.fired == 1);
      base.remove("root/v3");
      expect_true(listener.fired == 2);
   }

   test_that("one-time event callbacks run only once")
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

      expect_true(listener.fired == 0);
      base.remove("root/v2");
      expect_true(listener.fired == 1);
      base.remove("root/v3");
      expect_true(listener.fired == 1);
   }

   test_that("callbacks can be deregistered")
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

      expect_true(listener.fired == 0);
      base.remove("root/v2");
      expect_true(listener.fired == 1);

      base.removeEventListener("root", "abc");
      base.remove("root/v3");
      expect_true(listener.fired == 1);
   }

   test_that("start queries return only matching nodes")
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
      expect_true(listener.fired == 2);

      // should continue to fire for new data
      base.setValue("root/v5", core::json::Value("2"));
      expect_true(listener.fired == 3);
   }

   test_that("parents report a change when children change")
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
      expect_true(listener.fired == 0);

      // change a child
      base.setValue("root/foo/baz", core::json::Value("quux"));
      expect_true(listener.fired == 1);
   }

   test_that("initial structured data population succeeds")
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

      expect_true(ss.str() ==
                  "{\"bar\":{\"baz\":\"1\"},\"foo\":\"2\"}");

      expect_true(listener.fired == 1);
      expect_true(listener.key == "baz");
   }

   test_that("value change callbacks run")
   {
      Filebase base;
      testListener listener;

      boost::function<void(const std::string&, core::json::Value)> listenFn =
            boost::bind(&testListener::onEvent, &listener, _1, _2);
      base.addEventListener("/valtest", false,
            boost::make_shared<FilebaseEventListener>(
               listenFn, "txx", "", Value, false));

      // fire for initial value
      expect_true(listener.fired == 1);
      expect_true(listener.key == "valtest");

      base.setValue("/valtest", core::json::Value(false));

      expect_true(listener.fired == 2);
      expect_true(listener.key == "valtest");
      expect_true(listener.val.getBool() == false);

      base.setValue("/valtest", core::json::Value(true));

      expect_true(listener.fired == 3);
      expect_true(listener.key == "valtest");
      expect_true(listener.val.getBool() == true);
   }

   test_that("event listeners are reattached after a node is recreated")
   {
      Filebase base;
      testListener listener;

      boost::function<void(const std::string&, core::json::Value)> listenFn =
            boost::bind(&testListener::onEvent, &listener, _1, _2);
      base.addEventListener("/val/testval", false,
            boost::make_shared<FilebaseEventListener>(
               listenFn, "", "", Value, false));

      // fire for initial value
      expect_true(listener.fired == 1);
      expect_true(listener.key == "testval");

      // set value and verify listener fires
      base.setValue("/val/testval", core::json::Value(true));
      expect_true(listener.fired == 2);
      expect_true(listener.key == "testval");

      // remove the node
      base.remove("/val");

      // set value again and verify that it it's fired again
      base.setValue("/val/testval", core::json::Value(false));
      expect_true(listener.fired == 3);
      expect_true(listener.key == "testval");
   }
}

} // namespace filebase
} // namespace rstudio
