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

function Filebase(url) {
  var client = new WebSocket(url);
  var path = "";
  var connected = false;
  var messageQueue = [];

  client.onmessage = function(event) {
    var data = JSON.parse(event.data);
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

  function FilebaseNode(path) {
    var self = this;
    var data = null;
    var listeners = {};
    var children = {};
    self.set = function(val) {
      // save the data at this node
      data = val;

      // synchronize with the server
      var msg = {
        op: "set", 
        path: path,
        val: data,
      }
      sendMessage(JSON.stringify(msg));

      // fire events
      var receivers = listeners["value"];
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

    self.child = function(name) {
      var child = children[name];
      if (child)
        return child;
      child = new FilebaseNode(self.path + "/" + name);
      children[name] = child;
      return child;
    };

    self.on = function(evt, callback, cancelCallback, ctx) {
      if (typeof(listeners[evt]) === "undefined") {
        listeners[evt] = [];
      }
      listeners[evt].push({
        callback: callback,
        cancelCallback: cancelCallback, 
        context: ctx
      });
    }
  };

  // treat the base object as a reference to the root node for most operations
  var root = new FilebaseNode("");
  this.set = root.set;
  this.child = root.child;

  this.root = function() {
    return root;
  }
};

