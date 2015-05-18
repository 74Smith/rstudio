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

function Filebase(url) {
  var client = new WebSocket(url);
  var path = "";
  var connected = false;
  var messageQueue = [];

  client.onmessage = function(event) {
    var data = JSON.parse(event.data);
    if (data === null) {
      // TODO: run onCompleted callback
    } else if (data.type === "event") {
      root.child(data.path).fireEvent(data.event, data.data);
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
  var sendMessage = function(message) {
    if (!connected) 
      messageQueue.push(message);
    else
      client.send(message);
  }
  
  function DataSnapshot(data) {
    var self = this;
    self.val = function() {
      return data;
    }
  }

  function FilebaseNode(parent, path) {
    var self = this;
    var data = null;
    var listeners = {};
    var children = {};

    // Firebase node API implementation --------------------------------------
 
    self.set = function(val) {
      // save the data at this node
      data = val;

      // synchronize with the server
      var msg = {
        op: "set", 
        path: path,
        val: data,
      };
      sendMessage(JSON.stringify(msg));
      self.fireEvent("value", data);
    };

    self.child = function(name) {
      // deal with empty/null names
      if (name == null || name.length === 0)
        return null;
      
      // ignore leading slash
      if (name[0] === '/') {
        name = name.substr(1);
      }

      // recurse through / entries
      var slashPos = name.indexOf("/");
      if (slashPos >= 0) {
        // generate or look up the immediate child
        var child = self.child(name.substr(0, slashPos));

        // ask it to do the same 
        return child.child(name.substr(slashPos + 1));
      } else {
        var child = children[name];
        if (child)
          return child;
        child = new FilebaseNode(self, path + "/" + name);
        children[name] = child;
        return child;
      }
    };

    self.on = function(evt, callback, cancelCallback, ctx) {
      if (typeof(listeners[evt]) === "undefined") {
        listeners[evt] = [];
      }

      // add to local listener
      listeners[evt].push({
        callback: callback,
        cancelCallback: cancelCallback, 
        context: ctx
      });

      // listen on the server, too
      var msg = {
        op: "listen", 
        path: path,
        event: evt 
      };
      sendMessage(JSON.stringify(msg));
    }

    self.remove = function() {
      // synchronize with server
      var msg = {
        op: "remove", 
        path: path,
      };
      sendMessage(JSON.stringify(msg));

      // remove from parent
      if (parent) {
        parent.removeChild(nameFromPath(path), data);
      }
    };

    // Internal state management ---------------------------------------------
    self.fireEvent = function(evt, data) {
      var receivers = listeners[evt];
      if (receivers) {
        var snapshot = new DataSnapshot(data);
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
      self.fireEvent("child_removed", removedData);
    };
  };

  // treat the base object as a reference to the root node for most operations
  var root = new FilebaseNode(null, "");
  this.set = root.set;
  this.child = root.child;

  this.root = function() {
    return root;
  };

  this.close = function() {
    client.close();
  };
};

