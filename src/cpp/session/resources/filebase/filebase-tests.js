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

// ---------------------------------------------------------------------------
QUnit.module("Remote filebase", {
  beforeEach: function() {
    this.base = new Filebase("ws://localhost:8788");
  }, 
  afterEach: function() {
    this.base.child("test").remove();
    this.base.close();
  }
});

QUnit.test("onCompleted callbacks are run", function(assert) {
  var done = assert.async();
  this.base.child("test").set("1", function(result) {
    assert.equal(result, null);
    done();
  });
});

QUnit.test("invalid paths cause errors", function(assert) {
  var done = assert.async();
  this.base.child("test/invalid/node").remove(function (result) {
    assert.ok(result instanceof Error);
    done();
  });
});

QUnit.test("value callbacks are performed", function(assert) {
  var done = assert.async();
  this.base.child("test").set("1");
  this.base.child("test").on("value", function(data) {
    assert.equal(data.val(), "2");
    done();
  });
  this.base.child("test").set("2");
});

// ---------------------------------------------------------------------------
QUnit.module("Synchronization", {
  beforeEach: function() {
    this.baseA = new Filebase("ws://localhost:8788");
    this.baseB = new Filebase("ws://localhost:8788");
  }, 
  afterEach: function() {
    this.baseA.child("test").remove();
    this.baseA.close();
    this.baseB.close();
  }
});

QUnit.test("child_added events are fired", function(assert) {
  var done = assert.async();
  // emit data and add an event listener
  this.baseA.child("test/val1").set("one");
  this.baseA.child("test").on("child_added", function(data) {
    assert.equal(data.val(), "two");
    done();
  });

  // emit data to trigger the child_added event
  this.baseB.child("test/val2").set("two");
});

QUnit.test("child_removed events are fired", function(assert) {
  var done = assert.async();
  this.baseA.child("test/val1").set("one");
  this.baseA.child("test/val2").set("two");
  this.baseA.child("test").on("child_removed", function(data) {
    assert.equal(data.val(), "one");
    done();
  });
  this.baseB.child("test").child("val1").remove();
});

QUnit.test("simple value events are fired", function(assert) {
  var done = assert.async();
  this.baseA.child("test/val").set("before");
  this.baseA.child("test/val").on("value", function (data) {
    assert.equal(data.val(), "after");
    done();
  });
  this.baseB.child("test/val").set("after");
});

QUnit.test("complex value events are fired", function(assert) {
  var done = assert.async();
  this.baseA.child("test/val").set({a: "123", b: "456"});
  this.baseA.child("test/val").on("value", function (data) {
    assert.deepEqual(data.val(), {a: "a", b: "b"});
    done();
  });
  this.baseB.child("test/val").set({a: "a", b: "b"});
});

QUnit.test("pushes create new values", function(assert) {
  var doneA = assert.async();
  var doneB = assert.async();
  this.baseA.child("test/val").set({a: "123", b: "456"});
  this.baseA.child("test/val").on("child_added", function (data) {
    assert.equal(data.val(), "c");
    doneA();
  });
  this.baseB.child("test/val").push("c", function(result) {
    assert.equal(result, null);
    doneB();
  });
});

QUnit.test("disconnect events are fired", function(assert) {
  var doneA = assert.async();
  var doneB = assert.async();
  var self = this;
  self.baseA.child("test/val").set("val1", function(result) {
    self.baseA.child("test/val").onDisconnect().remove(function(result){
      assert.equal(result, null);
      doneA();
      self.baseB.child("test").on("child_removed", function(data) {
        doneB();
      });
      self.baseB.child("test/val").set("val2", function(result) {
        assert.equal(result, null);
        self.baseA.close();
      });
    });
  });

});

/*
QUnit.test("local and remote bases both receive events", function(assert) {
  var localDone = assert.async();
  var remoteDone = assert.async();
  var self = this;
  self.baseA.child("test/val/first").set("1", function(result) {
    assert.equal(result, null);
    self.baseA.child("test/val").on("child_added", function(data) {
      assert.equal(data.val(), "2");
      localDone();
    });
    self.baseB.child("test/val").on("child_added", function(data) {
      assert.equal(data.val(), "2");
      remoteDone();
    });
    self.baseB.child("test/val").set("2", function(result) {
      self.baseA.child("test/val/second").set("2");
    });
  });
});

*/
