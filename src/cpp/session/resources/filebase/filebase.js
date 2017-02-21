/*jshint browser:true, strict:false, curly:false, indent:2*/

/*
 * filebase.js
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

// "Filebase" is intended to provide a very limited emulation of the Firebase
// JavaScript API (see https://www.firebase.com/docs/web/api/) for the purpose
// of backing a Firepad edit session.
//
// Instantiate it like this:
//
// var ref = new Filebase("ws://host:port/");
// 

(function() {

// given a full path (i.e. /foo/bar/baz), return the last segment (i.e. baz)
function nameFromPath(path) {
  var idx = path.lastIndexOf("/");
  if (idx >= 0) {
    return path.substr(idx + 1);
  } else {
    return path;
  }
}

// returns a 16-character unique key; used when auto-creating keys for event
// listeners and nodes
function makeUniqueKey() {
  var alnum = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz".split("");
  var key = [];
  for (var i = 0; i < 16; i++) {
    key.push(alnum[0 | Math.random() * alnum.length]);
  }
  return key.join("");
}

// create and return a reference to the filebase at the given WebSocket URL
function Filebase(url, onOpened, onError) {
  var client       = new WebSocket(url);
  var path         = "";
  var connected    = false;
  var messageQueue = [];    // queue of messages to send
  var seq          = 1;     // message sequence # (monotonically increasing)
  var onCompleted  = {};    // pending onCompleted callbacks
  var curTrans     = null;  // whether we're currently processing a transaction
  var lastTransId  = 1;     // identifier for last transaction
  var onClosed     = [];    // functions to run when connection is closed

  client.onmessage = function(event) {
    var data = JSON.parse(event.data);
    if (data.type === "event") {
      // fire the event on the given node
      root.child(data.path).fireEvent(data.event, data.key, data.listen_key,
                                      data.data);
    } else if (data.seq && onCompleted[data.seq]) {
      // the 'seq' field is used to create an RPC-like layer over the 
      // websocket; when we send a message that requires a response, we
      // include a sequence number in the message. the server may send us any
      // number of messages prior to the response, but when it sends the 
      // response, it will include the client-provided sequence number, which
      // we pair here with the queued callback.
      if (data.type === "result")
        onCompleted[data.seq](data.data);
      else if (data.type === "error") 
        onCompleted[data.seq](new Error(data.message));

      // remove the callback now that it's been fired
      delete onCompleted[data.seq];
    }
  }; 

  client.onopen = function(event) {
    connected = true;

    // run supplied onopen handler if present
    if (typeof onOpened === "function") {
      onOpened();
    }

    // play any messages queued while we were waiting for the connection to
    // open
    processMessageQueue();
  };

  client.onclose = function(event) {
    connected = false;

    // play any onclosed actions
    for (var i = 0; i < onClosed.length; i++)
    {
      if (typeof onClosed[i] === "function") 
        onClosed[i]();
    }
  };

  client.onerror = function(event) {
    if (typeof onError === "function") {
      onError();
    }
  };

  var processMessageQueue = function() {
    // send any pending messages and clear the queue
    for (var idx = 0; idx < messageQueue.length; idx++) {
      client.send(messageQueue[idx]);
    }
    messageQueue = [];
  };

  // begins a transaction and returns the new transaction ID
  var beginTransaction = function() {
    curTrans = lastTransId++;
    return curTrans;
  };

  // ends the current transaction, if any
  var endTransaction = function() {
    curTrans = null;
    processMessageQueue();
  };
  
  // queue messages until the server connection exists
  var sendMessage = function(msg, completed, transId) {
    // queue messages not part of the current transaction
    if (!connected || (curTrans !== null && transId !== curTrans))
      messageQueue.push(JSON.stringify(msg));
    else
      client.send(JSON.stringify(msg));

    // if the caller wants to do something when the server responds to the
    // message, remember it
    if (completed && msg.seq) {
      onCompleted[msg.seq] = completed;
    }
  };
  
  // minimal implementation of a "snapshot"--a read-only copy of the server 
  // data at some point in time
  function DataSnapshot(key, data) {
    var self = this;
    self.val = function() {
      return data;
    };
    self.key = function() {
      return key;
    };
    self.child = function(key) {
      if (data !== null && data.hasOwnProperty(key)) {
        return new DataSnapshot(key, data[key]);
      } else {
        return new DataSnapshot(key, null);
      }
    };
  }

  // a query object; only implements a small subset of full node functionality
  function FilebaseQuery(parent, startKey) {
    var self = this;

    self.on = function(evt, callback, cancelCallback, ctx, once) {
      parent.onEvent(evt, callback, cancelCallback, ctx, startKey, false);
    };

    self.once = function(evt, callback, cancelCallback, ctx, once) {
      parent.onEvent(evt, callback, cancelCallback, ctx, startKey, true);
    };

    self.off = function(evt, callback, ctx) {
      parent.off(evt, callback, ctx);
    };
  }

  // the core data structure in the API: a reference to a particular point
  // in the server's data heirarchy. parameters:
  // parent:   this reference's parent (if any)
  // key:      this reference's name (e.g. for /foo/bar/baz, "baz")
  // path:     the full path to this reference
  function FilebaseRef(parent, key, path) {
    var self       = this;
    var listeners  = {};
    var listenKeys = {}; 
    var children   = {};
    var queries    = [];
    var nodeTrans  = null;

    // Private functions -----------------------------------------------------
    
    // retrieves the initial data when a listener is attached (by sending a
    // one-time value request to the server)
    self.getInitialData = function(evt, callback, cancelCallback, ctx, 
                                   startKey) {
      // create message requesting initial data
      var msg = {
        op:         "on",
        path:       path,
        event:      "value",
        once:       true,
        start_key:  startKey,
        new_values: false,
        key:        makeUniqueKey(),
        seq:        seq++
      };

      // create callback to be invoked when initial data is retrieved
      var listenCallback = function(data) {
        if (evt === "child_added") {
          for (var childKey in data.val()) {
            if (data.val().hasOwnProperty(childKey)) {
              var snapshot = new DataSnapshot(childKey, data.val()[childKey]);
              if (ctx)
                callback.call(ctx, snapshot);
              else
                callback(snapshot);
            }
          }
        } else {
          callback(data);
        }
      };

      // add to local listener set
      if (typeof(listeners["value"]) === "undefined") {
        listeners["value"] = [];
      }
      listeners["value"].push({
        callback:       listenCallback,
        cancelCallback: cancelCallback, 
        context:        ctx,
        key:            msg.key,
        once:           true
      });

      // send request to server
      sendMessage(msg, null, nodeTrans);
    };

    self.onEvent = function(evt, callback, cancelCallback, ctx, 
                            startKey, once) {
      // ensure we have an array to queue listeners to
      if (typeof(listeners[evt]) === "undefined") {
        listeners[evt] = [];
      }
      
      // get initial data if appropriate for event type
      if (evt === "child_added" || evt === "value") {
        // if we aren't registering a new callback, make a one-time request
        // for the initial value
        self.getInitialData(evt, callback, cancelCallback, ctx, startKey);
        if (once) {
          // if the data is only needed once, we don't need to register
          // an ongoing callback
          return;
        }
      }

      if (typeof(listenKeys[evt]) === "undefined") {
        // if we haven't established a listener on the server yet for this
        // event, do so
        listenKeys[evt] = makeUniqueKey();

        // create the message to send to the server
        var msg = {
          op:         "on",
          path:       path,
          event:      evt,
          once:       once,
          start_key:  "",
          new_values: true,
          key:        listenKeys[evt],
          seq:        seq++
        };

        sendMessage(msg, null, nodeTrans);
      } 

      // add to local listener set
      listeners[evt].push({
        callback:       callback,
        cancelCallback: cancelCallback, 
        context:        ctx,
        key:            listenKeys[evt],
        once:           once
      });
    };

    // Firebase node API implementation --------------------------------------
 
    self.set = function(val, completed) {
      // synchronize with the server
      var msg = {
        op:   "set", 
        path: path,
        val:  val,
        seq:  seq++
      };
      sendMessage(msg, completed, nodeTrans);
    };

    self.child = function(name) {
      // deal with empty/null names
      if (name === null || name.length === 0)
        return null;
      
      // ignore leading slash
      if (name[0] === '/') {
        name = name.substr(1);
      }

      // recurse through / entries
      var slashPos = name.indexOf("/");
      if (slashPos >= 0) {
        // generate or look up the immediate child
        var child1 = self.child(name.substr(0, slashPos));

        // ask it to do the same 
        return child1.child(name.substr(slashPos + 1));
      } else {
        // no slash, we're at a leaf node
        var child2 = children[name];
        if (child2)
          return child2;

        // no child with the given name was found; make a blank one
        child2 = new FilebaseRef(self, name, path + "/" + name);
        children[name] = child2;
        return child2;
      }
    };

    // add a recurring event listener
    self.on = function(evt, callback, cancelCallback, ctx, once) {
      self.onEvent(evt, callback, cancelCallback, ctx, "", false);
    };

    // add a single-shot event listener
    self.once = function(evt, callback, cancelCallback, ctx, once) {
      self.onEvent(evt, callback, cancelCallback, ctx, "", true);
    };

    // remove an existing event listener (of any type). if a parameter is 
    // missing, we presume that the caller wishes to remove listeners with
    // any value for that parameter, e.g. 
    // self.off() - remove all listeners
    // self.off("child_added") - remove all child_added listeners
    // self.off("child_added", fun) - remove just one listener
    self.off = function(evt, callback, ctx) {
      for (var type in listeners) {
        // skip inherited properties
        if (!listeners.hasOwnProperty(type))
          continue;

        // if an event type was specified, only remove events of that type
        if (typeof(evt) !== "undefined" && evt !== type) 
          continue;

        for (var idx = 0; idx < listeners[type].length; idx++) {
          listener = listeners[type][idx];

          // if a callback was specified, only remove that callback
          if (typeof(callback) !== "undefined" && 
              listener.callback !== callback) 
            continue;
          
          // remove the callback locally
          listeners[type].splice(idx, 1);
        }

        // if it's the last listener, remove the callback from the server
        if (listeners[type].length < 1)  {
          var msg = {
            op:     "off",
            path:   path,
            event:  type,
            key:    listenKeys[type],
            seq:    seq++
          };
          sendMessage(msg);

          delete listenKeys[type];
        }
      }
    };

    // removes this reference from the server
    self.remove = function(completed) {
      // synchronize with server
      var msg = {
        op:   "remove", 
        path: path,
        seq:  seq++
      };
      sendMessage(msg, completed);

      // remove from parent, too
      if (parent) {
        parent.removeChild(nameFromPath(path));
      }
    };

    self.root = function() {
      return root;
    };

    self.key = function() {
      return key;
    };

    self.parent = function() {
      return parent;
    };

    self.push = function(val, completed) {
      var child = self.child(makeUniqueKey());

      // if no value was passed, use null
      if (typeof(val) === "undefined") 
        val = null;

      // set the new child to the given value
      child.set(val, completed);
      return child;
    };

    self.onDisconnect = function() {
      return {
        remove: function(completed) {
          sendMessage({
            op:  "on_disconnect", 
            payload: {
              op:   "remove",
              path: path
            },
            seq: seq++
          }, completed);
        },
        set: function(value, completed) {
          sendMessage({
            op:  "on_disconnect", 
            payload: {
              op:    "set",
              path:  path,
              val:   value
            },
            seq: seq++
          }, completed);
        },
        cancel: function(completed) {
          sendMessage({
            op:   "cancel_disconnect", 
            path: path,
            seq:  seq++
          }, completed);
        }
      };
    };

    self.startAt = function(val, newStartKey) {
      // starting at values isn't supported; return a copy of this node with
      // the supplied start key
      var query = new FilebaseQuery(self, newStartKey);
      queries.push(query);
      return query;
    };

    self.transaction = function(updateFunction, completed, applyLocally) {
      // a transaction gets the current value, transforms it, and writes the
      // result. TODO: this needs to be guaranteed atomic, and under the 
      // original API the updateFunction can be run multiple times as new
      // values come in, until one is successfully committed.
      nodeTrans = beginTransaction();
      self.once("value", function(current) {
        var next = updateFunction(current.val());
        if (typeof(next) !== "undefined") {
          self.set(next, function() {
            endTransaction();
            nodeTrans = null;
            completed(null, true, new DataSnapshot(key, next));
          });
        } else {
          endTransaction();
          nodeTrans = null;
        }
      });
    };

    // Internal state management ---------------------------------------------
    self.fireEvent = function(evt, dataKey, listenKey, data) {
      // fire an event for all registered receivers of that event
      var receivers = listeners[evt];
      if (receivers) {
        var snapshot = new DataSnapshot(dataKey, data);
        for (var idx = 0; idx < receivers.length; idx++) {
          // not intended for this listener
          if (listenKey !== receivers[idx].key)
            continue;

          // invoke event listener
          if (receivers[idx].context)
            receivers[idx].callback.call(context, snapshot);
          else
            receivers[idx].callback(snapshot);

          // if this callback only wanted to be invoked once, clean it up 
          // immediately (and adjust index)
          if (receivers[idx].once) {
            receivers.splice(idx, 1);
            idx--;
          }

        }
        // if there are no more listeners, remove our listener key
        if (receivers.length < 1 &&
            typeof(listenKeys[evt]) !== "undefined") {
          delete listenKeys[evt];
        }
      }
    };

    self.removeChild = function(name) {
      delete children[name];
    };

    self.queries = function() {
      return queries;
    }
  }

  // treat the base object as a reference to the root node for most operations
  var root   = new FilebaseRef(null, null, "", "");
  this.set   = root.set;
  this.child = root.child;
  this.push  = root.push;

  this.root = function() {
    return root;
  };

  this.close = function() {
    // close the connection if it's currently open
    if (client.readyState === 1) 
      client.close();
  };

  this.onClose = function(fun) {
    onClosed.push(fun);
  };
}

// Exports
window.Firebase = {
  ServerValue: {
    TIMESTAMP: "_filebase_timestamp"
  }
};
window.Filebase = Filebase;

})();

