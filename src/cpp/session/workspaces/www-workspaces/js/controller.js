
// timestamp to track what version of the model we've seen
var modelTimestamp = 0;

// canvas for measuring fonts
var canvas = document.createElement("canvas");
var ctx = canvas.getContext("2d");

// formats a path rendered in a font so that its width doesn't exceed the given
// upper bound. 
function formatPath(path, font, width) {
   // set the font to use while testing paths
   ctx.font = font;
 
   // measure initial size and split path into pieces (consider: we could make
   // this smarter, but slower, by measuring each piece and biasing the removal
   // of longer path segments first)
   var measuredWidth = ctx.measureText(path).width;
   var parts = path.split("/");
 
   // remove pieces until the path is small enough
   var ellipsis = 0;
   while (measuredWidth > width) {
      // position to insert ellipsis
      if (parts.length > 4) {
        // if there are more than four segments, remove from the middle (leaving
        // leading segments and ending segments alone)
        ellipsis = 2;
      } else if (parts.length > 2) {
        // if there are two or three segments, remove second-to-outer segments
        ellipsis = 1;
      } else if (parts.length === 2) {
        // if there are only two segments, leave the last
        ellipsis = 0;
      } else {
        // don't remove the last segment
        break;
      }
 
      // replace the segment with a Unicode ellipsis and create the new path
      parts.splice(ellipsis, 1, "\u2026");
      path = parts.join("/");
 
      // remove the ellipsis itself for next iteration
      parts.splice(ellipsis, 1);
 
      // remeasure newly shortened path
      measuredWidth = ctx.measureText(path).width;
   }

   // if only have one segment and we're still over, just use that
   if (measuredWidth > width && parts.length === 1) {
     path = parts[0];
   }

   return path;
}

// formats time (in ms since epoch) to a friendly string
function formatTime(ms, inSeconds) {
   // convert fractional seconds to ms
   var now = new Date();
   var then = new Date(inSeconds ? ms * 1000 : ms);
   if (then.toLocaleDateString() === now.toLocaleDateString())
      return then.toLocaleTimeString();
   else
      return then.toLocaleDateString();
}

// indicates whether the given time is in the current day
function formatToday(ms) {
   var now = new Date();
   var then = new Date(ms);
   if (then.toLocaleDateString() === now.toLocaleDateString())
      return true;
   else
      return false;
}

function formatSize(bytes) {
   var labels = [ "B", "KB", "MB", "GB", "TB", "PB" ];
   var i = 0, divisor = 1;
   for (; (bytes / divisor) > 1024 && i < labels.length; i++)
      divisor *= 1024;
   return Math.round(bytes / divisor) + " " + labels[i]; 
}

// applies a formatting function over an array of objects
function applyFormatter(model, key, inputKey, outputKey, fun, args) {
   for (var i = 0; i < model[key].length; i++) {
      if (model[key][i][inputKey]) {
        model[key][i][outputKey] = fun.apply(this, 
              [model[key][i][inputKey]].concat(args));
      }
   }
}

// mutate the model for display in the view
function mutateModel(model) {

   // align with session status description in RStudio proper
   for (var i = 0; i < model.sessions.length; i++) {
      model.sessions[i].idle = model.sessions[i].running && 
                               !model.sessions[i].executing;
      if (model.sessions[i].display_name === "~") {
         model.sessions[i].display_name = "(Home)";
      }
   }

   // merge shared projects with MRU projects
   for (i = 0; i < model.shared_projects.length; i++) {
      var project = model.shared_projects[i];

      // see if the project already exists--if it does, don't overwrite it, but
      // mark it as shared
      var inMru = false;
      for (var j = 0; j < model.projects.length; j++) {
         if (model.projects[j].id === project.project_id) {
            model.projects[j].is_shared = true;
            inMru = true;
            break;
         }
      }
      if (inMru)
         continue;

      // extract project name from directory
      var projectName = project.project_dir.substring(
            project.project_dir.lastIndexOf("/") + 1);
      
      // ascertain the "last use" time for this project (for shared projects
      // this is the time the project was shared with us)
      var lastUsed = project.shared_at; 
      if (project.share_times) {
         for (j = 0; j < project.share_times.length; j++) {
            if (project.share_times[j].user === model.username) {
               lastUsed = project.share_times[j].time;
               break;
            }
         }
      }

      // add to the projects list
      model.projects.push({
         id:        project.project_id,
         last_used: lastUsed,
         name:      projectName,
         owner:     project.project_owner,
         path:      project.project_dir, 
         url:       project.url,
         is_shared: true
      });
   }

   // sort the projects list for recency
   model.projects.sort(function(p1, p2) {
      return p2.last_used - p1.last_used;
   });

   // don't allow list to grow unbounded--we get a max of 15 MRU projects from
   // the server, but after mixing in shared projects we could be left with a
   // longer list
   if (model.projects.length > 15) {
     model.projects = model.projects.slice(0, 15);
   }
   
   // format recent dates
   applyFormatter(model, "projects", "last_used", "last_used_formatted",
                  formatTime, [false]);
   applyFormatter(model, "projects", "last_used", "last_used_today",
                  formatToday, []);
   applyFormatter(model, "recently_published", "when", "when_formatted",
                  formatTime, [true]);
   applyFormatter(model, "sessions", "last_used", "last_used_formatted",
                  formatTime, [false]);

   // format session sizes
   applyFormatter(model, "sessions", "suspend_size", "suspend_size_formatted",
                  formatSize, []);
   
   // table of max widths for path (the screen size thresholds are from
   // Bootstrap's media queries); these values are duplicated in the
   // accompanying CSS file to apply a hard limit
   var widthThresholds = [
     // screen size  session width  dir width
     // -----------  -------------  ---------
     [1200,          275,           200      ],
     [ 992,          225,           155,     ],
     [ 768,          275,           110      ]
   ];
    
   // format all the displayed paths to fit their containers
   var pathFont = "12px 'Lucida Sans', 'DejaVu Sans', 'Lucida Grande', " + 
                  "'Segoe UI', Verdana, Helvetica, sans-serif";
   for (i = 0; i < widthThresholds.length; i++) {
      // apply this set of widths if it matches the screen size, or if it's
      // the lowest width for which we have sizes
      if (window.innerWidth >= widthThresholds[i][0] ||
          i === (widthThresholds.length - 1)) {
         // format displayed path names in session boxes
         applyFormatter(model, "sessions", "working_dir", "working_dir_formatted", 
                        formatPath, [pathFont, widthThresholds[i][1]]);
         applyFormatter(model, "sessions", "display_name", "display_name_formatted", 
                        formatPath, ["bold " + pathFont, widthThresholds[i][1]]);

         // format displayed path names in tables
         applyFormatter(model, "projects", "path", "path_formatted", 
                        formatPath, [pathFont, widthThresholds[i][2]]);
         applyFormatter(model, "recently_published", "appPath", "path_formatted", 
                        formatPath, [pathFont, widthThresholds[i][2]]);
         break; 
      } 
   }
   
   // sort published content into apps and reports
   model.published_apps = [];
   model.published_reports = [];
   for (i = 0; i < model.recently_published.length; i++) {
      var published = model.recently_published[i];

      // heuristic for distinguishing apps from reports
      var ext = published.appPath.substring(
            published.appPath.lastIndexOf(".") + 1);
      if (ext === "R" || ext === "r" || ext.length > 4) {
         // single-file Shiny apps or directories
         model.published_apps.push(published);
      } else {
         // other file extensions
         model.published_reports.push(published);
      }
   }
   
   // mark presence/absence
   model.has_sessions  = model.sessions.length > 0;
   model.has_projects  = model.projects.length > 0;
   model.has_apps      = model.published_apps.length > 0;
   model.has_reports   = model.published_reports.length > 0;
   model.has_published = model.has_apps || model.has_reports;
  
   return model;
}

function initBehavior() {
   function setSessionHighlight(href, highlight) {
      // strip querystring from URL
      var idx = href.lastIndexOf("?");
      if (idx > 0)
         href = href.substr(0, idx);
        
      // highlight matching elements
      var matching = $("div[data-project-url='" + href + "']");
      if (highlight)
         matching.addClass("hijack");
      else
         matching.removeClass("hijack");
   }

   $(".project-link").mouseover(function(evt) {
      setSessionHighlight(evt.target.href, true);
   });

   $(".project-link").mouseout(function(evt) {
      setSessionHighlight(evt.target.href, false);
   });
}

// track current request
var modelXHR = null;

// cancel any existing update
function cancelActiveUpdate() {
   if (modelXHR !== null) {
      modelXHR.abort();
      modelXHR = null;
   }
}

// establish browser agnostic names for hidden and visibilityChange events
var hidden, visibilityChange; 
if (typeof document.hidden !== "undefined") {
   hidden = "hidden";
   visibilityChange = "visibilitychange";
} else if (typeof document.mozHidden !== "undefined") {
   hidden = "mozHidden";
   visibilityChange = "mozvisibilitychange";
} else if (typeof document.msHidden !== "undefined") {
   hidden = "msHidden";
   visibilityChange = "msvisibilitychange";
} else if (typeof document.webkitHidden !== "undefined") {
   hidden = "webkitHidden";
   visibilityChange = "webkitvisibilitychange";
}
   
function pageIsHidden() {
   if (typeof document[hidden] !== "undefined")
      return document[hidden];
   else
      return false;
}

var lastModel;

// update the model 
function updateModel() {
   
   cancelActiveUpdate();
   
   modelXHR = $.ajax("model?timestamp=" + modelTimestamp, {
      
      success: function(model) {
         // update timestamp
         modelTimestamp = model.timestamp;

         // before updating the view, get the list of selected checkboxes
         // so we can reselect them after refreshing the view
         var checkedBoxes = document.querySelectorAll('input[name=sessionCheckboxes]:checked');

         // get the state of the confirmation modal
         var modalShown = ($("#session-tools-modal").data('bs.modal') || {}).isShown ||
                          ($("#no-sessions-modal").data('bs.modal') || {}).isShown;

         // if the modal is shown, don't update the view
         // this gets around all sorts of glitchiness with refreshing
         // the page when a modal is displayed
         // the model will be updated next pass after the dialog is dismissed
         if (!modalShown) {
            // update view
            var template = $('#viewTemplate').html();
            var html = Mustache.to_html(template, mutateModel(model));
            $('#view').html(html);

            // recheck the boxes that were checked
            for (var i = 0; i < checkedBoxes.length; ++i) {
               var checkBox = document.querySelector("input[type='checkbox'][value='" + checkedBoxes[i].value + "']");
               if (checkBox) {
                  checkBox.checked = true;
               }
            }

            // reset the opacity for the session elements
            opacityChangedSessions.forEach(function(session) {
               var checkBox = document.querySelector("input[type='checkbox'][value='" + session + "']");
               if (checkBox) {
                  var parent = checkBox.parentElement;
                  parent.style.opacity = 0.5;
               }
            });

            // clear opacity of sessions that are being operated on
            // that have just become suspended and uncheck their boxes
            if (lastModel)
            {
               opacityChangedSessions.forEach(function(session) {
                  for (var i = 0; i < model.sessions.length; ++i) {
                     var modelSession = model.sessions[i];
                     if (session === modelSession.id && !modelSession.running) {
                        var element = lastModel.sessions.find(function(value) { return value.running; });
                        if (element) {
                           var checkBox = document.querySelector("input[type='checkbox'][value='" + session + "']");
                           if (checkBox) {
                              checkBox.checked = false;
                              var parent = checkBox.parentElement;
                              parent.style.opacity = 1.0;
                              opacityChangedSessions.delete(checkBox.value);
                           }
                        }
                     }
                  }
               });
            }

            // initialize behaviors on new elements
            initBehavior();
         }

         lastModel = model;

         // long poll for the model again
         if (!pageIsHidden())
            updateModel();
      },
        
      error: function(jqXHR, exception) {
         if (jqXHR.statusText !== "abort") {
            console.log("Error updating model: ");
            console.log(jqXHR);
            console.log(exception);
         }
      }
   });
}

// stop/restart on page visiblity changes
function handlePageVisibilty() {
   
   // register for page visibility changes if we've got them
   if (typeof document.addEventListener !== "undefined" && 
       typeof document[hidden] !== "undefined") {
     
      // Handle page visibility change   
      document.addEventListener(visibilityChange, 
         function () {
            if (pageIsHidden()) {
               cancelActiveUpdate();
            } else {
               updateModel();
            }
         }, 
         false
      );
   }
}

function getSessionObject(sessionId) {
   if (lastModel) {
      return lastModel.sessions.find(function(element) { return element.id === sessionId; });
   }
}

function getSelectedSessions(operation) {
   var sessionIds = "";
   var filtered = false;

   var checkedBoxes = document.querySelectorAll('input[name=sessionCheckboxes]:checked');

   for (var i = 0; i < checkedBoxes.length; ++i) {
      var sessionId = checkedBoxes[i].value;

      if (operation === "suspend") {
         // filter out sessions that are already suspended
         var session = getSessionObject(sessionId);
         if (session && !session.running) {
            filtered = true;

            // un-check the checkbox as this session will not be acted on
            checkedBoxes[i].checked = false;
            continue;
         }
      }

      sessionIds += (sessionId + ",");
   }

   // remove the trailing ',' character, if any
   sessionIds = sessionIds.replace(/,+$/, "");
   return [sessionIds, filtered];
}

// global to track what sessions have had their opacity changed
// we need this so we can properly restore it after a long poll
var opacityChangedSessions = new Set();

function getLaunchSpec(url) {
   var modal = $("#launcher-modal");
   var launcher = launcherUi(document.getElementById("launcher-modal-body"));
   modal.modal('show');
   $('#launcher-modal-ok').one('click', function() {
      alert(launcher.getLaunchSpec().cluster);
   });
}

function performSessionOperation(operation) {
   var ret = getSelectedSessions(operation);
   var selectedSessions = ret[0];
   var filtered = ret[1];

   var operationString = "";
    var operationTitle = "";
   if (operation === "shutdown") {
       operationString = "quit";
       operationTitle = "Quit Sessions";
   }
   else if (operation === "kill") {
       operationString = "force quit";
       operationTitle = "Force Quit Sessions";
   }
   else if (operation === "suspend") {
       operationString = "suspend";
       operationTitle = "Suspend Sessions";
   }

   if (!selectedSessions) {
      if (!filtered) {
         var notificationString = "Please select at least one session to " + operationString + ".";
         document.getElementById('no-sessions-modal-text').innerText = notificationString;
         $('#no-sessions-modal').modal("show");
      }
      return;
   }

   var confirmationString = "Are you sure you want to " + operationString + " all of the selected R sessions? ";
   if (operation !== "suspend") {
       confirmationString += "All of the open files in the sessions will be closed without saving, " +
                            "and the data in the R global environment will be lost.";
   }
   if (operation === "kill") {
      confirmationString += "\n\nAdditionally, all child processes of the sessions will be killed.";
   }

   document.getElementById('session-tools-modal-text').innerText = confirmationString;
   document.getElementById('session-tools-modal-ok').innerText = operationTitle;

   $('#session-tools-modal').modal("show");
   $('#session-tools-modal-ok').one('click', function() {
      $('#session-tools-modal').modal("hide");

      // change the opacity of the selected sessions until they are
      // updated (on success of killing/shutting it down or suspending) or a timeout occurs
      var checkedBoxes = document.querySelectorAll('input[name=sessionCheckboxes]:checked');
      for (var i = 0; i < checkedBoxes.length; ++i) {
         var parentElement = checkedBoxes[i].parentElement;
         parentElement.style.opacity = 0.5;

         opacityChangedSessions.add(checkedBoxes[i].value);
      }

      window.setTimeout(function() {
         for (var i = 0; i < checkedBoxes.length; ++i) {
            var checkBox = document.querySelector("input[type='checkbox'][value='" + checkedBoxes[i].value + "']");
            if (checkBox) {
               for (var j = 0; j < checkBox.parentElement.children.length; ++j) {
                  checkBox.parentElement.style.opacity = 1.0;
               }
            }
            opacityChangedSessions.delete(checkedBoxes[i].value);
         }
       }, 30000);

      request = $.ajax(operation + "_sessions?sessionIds=" + selectedSessions, {

         success: function() {
         },

         error: function(request, exception) {
            if (request.statusText !== "abort") {
               operationError = "";
               if (operation === "shutdown") {
                   operationError = "Error shutting down sessions";
               }
               else if (operation === "kill") {
                   operationError = "Error force quitting sessions";
               }
               else if (operation === "suspend") {
                   operationError = "Error suspending sessions";
               }

               console.log(operationError);
               console.log(request);
               console.log(exception);

               alert(operationError);
            }
         }
      });
   });

   // register modal cancel handler to clear pending continuations
   // this prevents the modal dialog from executing previously canceled session operations
   $('#session-tools-modal-cancel').one('click', function() {
      $('#session-tools-modal-ok').off();
   });
}

var sessionToolsDisplay = undefined;
function setSessionToolsViewable(isViewable) {
   var sessionTools = document.getElementsByName("session-tools");
   if (isViewable) {
      for (var i = 0; i < sessionTools.length; ++i) {
         sessionTools[i].style.display = sessionToolsDisplay;
      }
   }
   else {
      for (var i = 0; i < sessionTools.length; ++i) {
         sessionToolsDisplay = sessionTools[i].style.display;
         sessionTools[i].style.display = 'none';
      }
   }
}

// initialization
$(document).ready(function(){
   // update the model (updateModel will call itslef
   // back to long poll for model changes)
   updateModel();
   
   // register for page visibilty changes to stop and 
   // restart long polling
   handlePageVisibilty();
});

// add array.find() support for browsers that do not support it
// https://tc39.github.io/ecma262/#sec-array.prototype.find
if (!Array.prototype.find) {
  Object.defineProperty(Array.prototype, 'find', {
    value: function(predicate) {
     // 1. Let O be ? ToObject(this value).
      if (this == null) {
        throw new TypeError('"this" is null or not defined');
      }

      var o = Object(this);

      // 2. Let len be ? ToLength(? Get(O, "length")).
      var len = o.length >>> 0;

      // 3. If IsCallable(predicate) is false, throw a TypeError exception.
      if (typeof predicate !== 'function') {
        throw new TypeError('predicate must be a function');
      }

      // 4. If thisArg was supplied, let T be thisArg; else let T be undefined.
      var thisArg = arguments[1];

      // 5. Let k be 0.
      var k = 0;

      // 6. Repeat, while k < len
      while (k < len) {
        // a. Let Pk be ! ToString(k).
        // b. Let kValue be ? Get(O, Pk).
        // c. Let testResult be ToBoolean(? Call(predicate, T, « kValue, k, O »)).
        // d. If testResult is true, return kValue.
        var kValue = o[k];
        if (predicate.call(thisArg, kValue, k, o)) {
          return kValue;
        }
        // e. Increase k by 1.
        k++;
      }

      // 7. Return undefined.
      return undefined;
    }
  });
}

