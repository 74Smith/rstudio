/*jshint browser:true, strict:false, curly:false, indent:2*/
/*
 * filebase-tests.js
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

QUnit.module("Local filebase", {
  beforeEach: function() {
    this.base = new Filebase("ws://localhost:8788");
  }
});

QUnit.test("value callbacks are performed", function(assert) {
  var done = assert.async();
  this.base.child("v1").on("value", function(data) {
    assert.equal(data.val(), "1");
    done();
  });
  this.base.child("v1").set("1");
});


QUnit.module("Synchronization", {
  beforeEach: function() {
    this.baseA = new Filebase("ws://localhost:8788");
    this.baseB = new Filebase("ws://localhost:8788");
  }
});


