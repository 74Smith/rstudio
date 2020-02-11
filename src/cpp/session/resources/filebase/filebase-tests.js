/*jshint browser:true, strict:false, curly:false, indent:2*/
/*
 * filebase-tests.js
 *
 * Copyright (C) 2009-20 by RStudio, PBC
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
// QUnit-based tests for filebase.js and underlying Firebase emulator
//
// To run these tests:
//
// 1. Build RStudio Pro
// 
// 2. Navigate to the folder containing the 'filebase' executable. In an 
//    installed version, this executable is in:
//
//    /usr/lib/rstudio-server/bin/filebase
//
// 3. Start the filebase executable on port 8788. Changing the log level is 
//    also helpful for debugging.
//
//    ./filebase --port 8788 --log-level 2
//
// 4. Open a web browser and navigate to filebase-tests.html on your local
//    file system (e.g. file:///home/user/...)
//
// The tests will automatically run when the page is loaded.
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
  var done1 = assert.async();
  var done2 = assert.async();
  var fired = false;
  var self = this;
  self.base.child("test").set("1");
  self.base.child("test").on("value", function(data) {
    // we should get two callbacks, one for the initial data and one for 
    // subsequent values
    if (!fired) {
      assert.equal(data.val(), "1");
      done1();
      fired = true;
      self.base.child("test").set("2");
    } else {
      assert.equal(data.val(), "2");
      done2();
    }
  });
});

QUnit.test("server timestamps are issued", function(assert) {
  var done = assert.async();
  this.base.child("test").on("value", function(data) {
    // ignore initial null value
    if (data.val() === null || data.val() === {})
      return;
    assert.equal(typeof data.val(), "number");
    assert.ok(data.val() > 1024);
    done();
  });
  this.base.child("test").set(firebase.database.ServerValue.TIMESTAMP);
});

QUnit.test("start queries return only matching nodes", function(assert) {
  var done = assert.async();
  this.base.child("test/val1").set("1");
  this.base.child("test/val2").set("2");
  this.base.child("test/val3").set("3");
  this.base.child("test").startAt(null, "val3")
           .on("child_added", function(data) {
    assert.equal(data.val(), "3");
    done();
  });
});

QUnit.test("start value snapshots return all matching nodes", function(assert) {
  var done = assert.async();
  this.base.child("test/val1").set("1");
  this.base.child("test/val2").set("2");
  this.base.child("test/val3").set("3");
  this.base.child("test").startAt(null, "val2")
           .once("value", function(data) {
    assert.deepEqual(data.val(), {
      "val2": "2",
      "val3": "3"
    });
    done();
  });
});

QUnit.test("multiple start queries receive only matching data", function(assert) {
  var done1 = assert.async();
  var done2 = assert.async();
  var fired1 = 0;
  var fired2 = 0;
  var self = this;
  self.base.child("test/val1").set("1");
  self.base.child("test/val2").set("2");
  self.base.child("test/val3").set("3", function(result) {
    self.base.child("test").startAt(null, "val2")
             .on("child_added", function(data) {
               if (fired2 === 0)
                 assert.equal(data.val(), "2");
               else if (fired2 === 1)
                 assert.equal(data.val(), "3");
               else if (fired2 === 2)
                 assert.equal(data.val(), "4");
               fired2++;
               if (fired2 === 3) 
                 done2();
             });
    self.base.child("test").startAt(null, "val3")
             .on("child_added", function(data) {
               if (fired1 === 0)
                 assert.equal(data.val(), "3");
               else if (fired1 === 1)
                 assert.equal(data.val(), "4");
               fired1++;
               if (fired1 === 2)
                 done1();
             });
    self.base.child("test/val4").set("4");
  });
});

QUnit.test("one-time callbacks fire only once", function(assert) {
  var done = assert.async();
  var fired = false;
  var self = this;
  self.base.child("test").set("1");
  self.base.child("test").once("value", function(data) {
     // because this callback is only set to fire once, it should receive the
     // initial value and not subsequent values
     assert.equal(data.val(), "1");
  });
  self.base.child("test").set("2");
  self.base.child("test").set("3", function(result) { 
    self.base.child("test").once("value", function(data) {
       assert.equal(data.val(), "3");
       done();
    });
  });
});

QUnit.test("all callbacks fire when data is added", function(assert) {
  var done1_1 = assert.async();
  var done1_2 = assert.async();
  var done2_1 = assert.async();
  var done2_2 = assert.async();
  var fired1 = false;
  var fired2 = false;
  var self = this;
  self.base.child("test/val2").set("2");
  // add first listener
  self.base.child("test").startAt(null, "val2").on("child_added", function(data) {
    if (!fired1) {
      assert.equal(data.val(), "2");
      done1_1();
      fired1 = true;
      self.base.child("test/val3").set("3");
    } else {
      assert.equal(data.val(), "3");
      done1_2();
      window.setTimeout(function() {
        // when first listener is done firing, hook up second listener
        self.base.child("test").on("child_added", function(data) {
          if (!fired2) {
            assert.equal(data.val(), "2");
            done2_1();
            fired2 = true;
          } else {
            assert.equal(data.val(), "3");
            done2_2();
          }
        });
      });
    }
  });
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
  var done1 = assert.async();
  var done2 = assert.async();
  var fired = false;
  // emit data and add an event listener
  this.baseA.child("test/val1").set("one");
  this.baseA.child("test").on("child_added", function(data) {
    if (!fired) {
      // first fire for existing data
      assert.equal(data.val(), "one");
      done1();
      fired = true;
    } else {
      // then fire for new data
      assert.equal(data.val(), "two");
      done2();
    }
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
  var fired = false;
  this.baseA.child("test/val").set("before");
  this.baseA.child("test/val").on("value", function (data) {
    // ignore initial value
    if (!fired) {
      fired = true;
      return;
    }
    assert.equal(data.val(), "after");
    done();
  });
  this.baseB.child("test/val").set("after");
});

QUnit.test("complex value events are fired", function(assert) {
  var done1 = assert.async();
  var done2 = assert.async();
  var fired = false;
  this.baseA.child("test/val").set({a: "123", b: "456"});
  this.baseA.child("test/val").on("value", function (data) {
    // ignore initial value
    if (!fired) {
      fired = true;
      done1();
      return;
    }
    assert.deepEqual(data.val(), {a: "a", b: "b"});
    done2();
  });
  this.baseB.child("test/val").set({a: "a", b: "b"});
});

QUnit.test("pushes create new values", function(assert) {
  var doneA = assert.async();
  var doneB = assert.async();
  this.baseA.child("test/val").set({a: "123", b: "456"});
  this.baseA.child("test/val").on("child_added", function (data) {
    // will fire a couple of times for "a" and "b" -- we're not done until
    // we get the value for "c"
    if (data.val() === "c") {
      doneA();
    }
  });
  this.baseB.child("test/val").push("c", function(result) {
    assert.equal(result, null);
    doneB();
  });
});

QUnit.test("disconnect removal events are fired", function(assert) {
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


QUnit.test("disconnect set events are fired", function(assert) {
  var doneA = assert.async();
  var doneB = assert.async();
  var firedB = false;
  var self = this;
  self.baseA.child("test/val").set("val1", function(result) {
    self.baseA.child("test/val").onDisconnect().set("val2", function(result) {
      assert.equal(result, null);
      doneA();
      self.baseB.child("test/val").on("value", function(data) {
        if (!firedB) {
          // initial value
          assert.equal(data.val(), "val1");
          self.baseA.close();
          firedB = true;
        } else {
          // value after connection to base A is closed
          assert.equal(data.val(), "val2");
          doneB();
        }
      });
    });
  });
});

QUnit.test("disconnect cancel events clear pending operations", function(assert) {
  var done = assert.async();
  var self = this;
  // set the initial value
  self.baseA.child("test/val").set({val1: "1", val2: "2"}, function(result) {
    // propose a value to set on disconnect
    self.baseA.child("test/val/val1").onDisconnect().set("one");
    self.baseA.child("test/val/val2").onDisconnect().set("two", function (result) {
      // cancel set for the first value (but not the second)
      self.baseA.child("test/val/val1").onDisconnect().cancel(function (result) {
        // close the connection
        self.baseA.close();

        // wait for the event loop, then ensure that the value reflects that
        // the second disconnect handler but not the first
        window.setTimeout(function() {
          self.baseB.child("test/val").on("value", function(data) {
            assert.deepEqual(data.val(), {val1: "1", val2: "two"});
            done();
          });
        });
      });
    });
  });
});



