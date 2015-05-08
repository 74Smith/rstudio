/*
 * FilebaseTests.cpp
 *
 * Copyright (C) 2009-15 by RStudio, Inc.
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

#include "FilebaseNode.hpp"
#include "Filebase.hpp"

namespace rstudio {

context("data")
{
   test_that("a simple value can be set")
   {
      Filebase base;
      base.setValue("root/v1", "1");
      expect_true(base.getValue("root/v1") == "1");
   }

   test_that("long paths are supported")
   {
      Filebase base;
      base.setValue("root/child/and/another/child/v2", "2");
      expect_true(base.getValue("root/child/and/another/child/v2") == "2");
   }

   test_that("data snapshots work")
   {
      Filebase base;

      // create a simple heirarchy
      base.setValue("root/v1", "1");
      base.setValue("root/v2", "2");
      base.setValue("root/v3/v4", "34");

      // take a snapshot from the root
      core::json::Value data = base.dataSnapshot("root");
      std::ostringstream ss;
      core::json::write(data, ss);

      // verify that the snapshot is represented correctly in json
      expect_true(ss.str() ==
                  "{\"v1\":\"1\",\"v2\":\"2\",\"v3\":{\"v4\":\"34\"}}");
   }
}

}
