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

// TODO: wrap in closure.

function nameFromPath(path) {
  var idx = path.lastIndexOf("/");
  if (idx >= 0) {
    return path.substr(idx + 1);
  } else {
    return path;
  }
}

function makeUniqueKey() {
  var alnum = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz".split("");
  var key = [];
  for (var i = 0; i < 16; i++) {
    key.push(alnum[0 | Math.random() * alnum.length]);
  }
  return key.join("");
}

function Filebase(url) {
  var client       = new WebSocket(url);
  var path         = "";
  var connected    = false;
  var messageQueue = [];    // queue of messages to send
  var seq          = 1;     // message sequence # (monotonically increasing)
  var onCompleted  = {};    // pending onCompleted callbacks

  client.onmessage = function(event) {
    var data = JSON.parse(event.data);
    if (data.type === "event") {
      root.child(data.path).fireEvent(data.event, data.key, data.data);
    } else if (data.seq && onCompleted[data.seq]) {
      // there's an onCompleted callback; run it and remove
      if (data.type === "result")
        onCompleted[data.seq](data.data);
      else if (data.type === "error") 
        onCompleted[data.seq](new Error(data.message));

      delete onCompleted[data.seq];
    }
  }; 

  client.onopen = function(event) {
    connected = true;

    // send any pending messages and clear the queue
    for (var idx = 0; idx < messageQueue.length; idx++) {
      client.send(messageQueue[idx]);
    }
    messageQueue = [];
  };
  
  // queue messages until the server connection exists
  var sendMessage = function(msg, completed) {
    if (!connected) 
      messageQueue.push(JSON.stringify(msg));
    else
      client.send(JSON.stringify(msg));

    // if the caller wants to do something when the server responds to the
    // message, remember it
    if (completed && msg.seq) {
      onCompleted[msg.seq] = completed;
    }
  };
  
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

  function FilebaseNode(parent, key, path) {
    var self = this;
    var data = null;
    var listeners = {};
    var children = {};

    // Private functions -----------------------------------------------------

    var onEvent = function(evt, callback, cancelCallback, ctx, once) {
      if (typeof(listeners[evt]) === "undefined") {
        listeners[evt] = [];
      }

      // create a unique id for the listener
      var key = makeUniqueKey();

      // add to local listener
      listeners[evt].push({
        callback:       callback,
        cancelCallback: cancelCallback, 
        context:        ctx,
        key:            key
      });

      // listen on the server, too
      var msg = {
        op:    "on", 
        path:  path,
        event: evt,
        once:  once,
        key:   key,
        seq:   seq++
      };
      sendMessage(msg);
    };

    // Firebase node API implementation --------------------------------------
 
    self.set = function(val, completed) {
      // save the data at this node
      data = val;

      // synchronize with the server
      var msg = {
        op:   "set", 
        path: path,
        val:  data,
        seq:  seq++
      };
      sendMessage(msg, completed);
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
        var child2 = children[name];
        if (child2)
          return child2;
        child2 = new FilebaseNode(self, name, path + "/" + name);
        children[name] = child2;
        return child2;
      }
    };

    self.on = function(evt, callback, cancelCallback, ctx, once) {
      onEvent(evt, callback, cancelCallback, ctx, false);
    };

    self.once = function(evt, callback, cancelCallback, ctx, once) {
      onEvent(evt, callback, cancelCallback, ctx, true);
    };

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

          // remove the callback from the server
          var msg = {
            op:     "off",
            path:   path,
            event:  type,
            key:    listener.key,
            seq:    seq++
          };
          sendMessage(msg);
          
          // remove the callback locally
          listeners[type] = listeners[type].splice(idx, 1);
        }
      }
    };

    self.remove = function(completed) {
      // synchronize with server
      var msg = {
        op:   "remove", 
        path: path,
        seq:  seq++
      };
      sendMessage(msg, completed);

      // remove from parent
      if (parent) {
        parent.removeChild(nameFromPath(path), data);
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
        cancel: function() {
          // NYI
        }
      };
    };

    self.startAt = function(val, startKey) {
      // Intended to create a query object, but for now just return our entire
      // contents.
      return self;
    };

    self.transaction = function(updateFunction, completed, applyLocally) {
      // a transaction gets the current value, transforms it, and writes the
      // result. TODO: this needs to be guaranteed atomic, and under the 
      // original API the updateFunction can be run multiple times as new
      // values come in, until one is successfully committed.
      self.once("value", function(current) {
        var next = updateFunction(current.val());
        if (typeof(next) !== "undefined") {
          self.set(next, function() {
            completed(null, true, new DataSnapshot(key, next));
          });
        }
      });
    };

    // Internal state management ---------------------------------------------
    self.fireEvent = function(evt, dataKey, data) {
      var receivers = listeners[evt];
      if (receivers) {
        var snapshot = new DataSnapshot(dataKey, data);
        for (var idx = 0; idx < receivers.length; idx++) {
          if (receivers[idx].context)
            receivers[idx].callback.call(context, snapshot);
          else
            receivers[idx].callback(snapshot);
        }
      }
    };

    self.removeChild = function(name, removedData) {
      delete children[name];
    };
  }

  // treat the base object as a reference to the root node for most operations
  var root = new FilebaseNode(null, null, "");
  this.set = root.set;
  this.child = root.child;
  this.push = root.push;

  this.root = function() {
    return root;
  };

  this.close = function() {
    // close the connection if it's currently open
    if (client.readyState === 1) 
      client.close();
  };
}

// Export
window.Firebase = {
  ServerValue: {
    TIMESTAMP: "_filebase_timestamp"
  }
};


