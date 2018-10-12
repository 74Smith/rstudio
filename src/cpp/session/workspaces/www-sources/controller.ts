/*
 * 
 * controller.ts
 *
 * Copyright (C) 2018 by RStudio, Inc.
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

/// <reference path="../../../server/launcher/www-sources/launcher.ts" />
/// <reference path="model.ts" />
/// <reference path="find.ts" />
/// <reference path="filter.ts" />
/// <reference path="display.ts" />
/// <reference path="launch.ts" />

enum ModelUpdate {
   UpdateInitial,
   UpdateResume
}

function allSessionBoxes(): NodeListOf<HTMLInputElement> {
   return document.querySelectorAll('input[name=sessionCheckboxes]');
}

function selectedSessionBoxes(): NodeListOf<HTMLInputElement> {
   return document.querySelectorAll('input[name=sessionCheckboxes]:checked');
}

function sessionBox(session: string): HTMLInputElement {
   return document.querySelector("input[type='checkbox'][value='" + session + "']");
}

function initBehavior() {
   function setSessionHighlight(id: string, highlight: boolean) {
      // highlight matching elements
      let matching = $("div[data-project-id='" + id + "']");
      if (highlight)
         matching.addClass("hijack");
      else
         matching.removeClass("hijack");
   }

   $(".project-link").mouseover(function(evt) {
      let link: HTMLAnchorElement = <HTMLAnchorElement>evt.target;
      setSessionHighlight(link.getAttribute("data-project-id"), true);
   });

   $(".project-link").mouseout(function(evt) {
      let link: HTMLAnchorElement = <HTMLAnchorElement>evt.target;
      setSessionHighlight(link.getAttribute("data-project-id"), false);
   });


   for (let modal of ["#no-sessions-modal", "#launcher-modal", "#session-tools-modal"]) {
      $(modal).on("hidden.bs.modal", () => {
         // the display can become stale while a modal dialog is up; if it does, then re-sync it
         // once the dialog has been dismissed
         if (displayStale) {
            syncViewToModel(display);
         }
      });
   }
}

// track current request
let modelXHR = null;
let statusXHR: XMLHttpRequest  = null;

// cancel any existing update
function cancelActiveUpdate() {
   if (modelXHR !== null) {
      modelXHR.abort();
      modelXHR = null;
   }
}

// establish browser agnostic names for hidden and visibilityChange events
interface Document {
   mozHidden: any;
   msHidden: any;
   webkitHidden: any;
}

let hidden, visibilityChange; 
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

// last observed display model
let display: DisplayModel = null;
let displayStale = false;

function syncViewToModel(model: DisplayModel) {
   // check to see whether a modal is up; if it is, just mark as stale and return. this can happen
   // easily if e.g. a dialog happens to be up when the model updates periodically. we'll re-sync
   // the display once the dialog dismisses.
   let backdrop = document.getElementsByClassName("modal-backdrop");
   if (backdrop.length > 0) {
      displayStale = true;
      return;
   }

   // mark the display as no longer stale
   displayStale = false;

   // if this model contains a pending session launch which is already running, navigate there
   // immediately
   if (pendingSession !== null) {
      for (let session of display.model.sessions) {
         // only fulfill requests that occurred fewer than a couple of seconds ago, and are already
         // running
         if (session.id === pendingSession.id &&
             session.job_status === "Running" &&
             (Date.now() - pendingSession.when) < 2000) {
            window.location.href = pendingSession.url;
            return;
         }
      }
   }

   // forget any pending session launch (if it didn't come back in this model refresh, we
   // aren't interested)
   pendingSession = null;

   // before updating the view, get the list of selected checkboxes
   // so we can reselect them after refreshing the view
   let checkedBoxes: NodeListOf<HTMLInputElement> = selectedSessionBoxes();

   // get the CSS class names on the completed row; this preserves whether it's expanded/collapsed
   // (note that the row won't exist on the initial build of the template)
   let completedClass: string = null;
   let completedRow = document.getElementById("completed-row");
   if (completedRow !== null) {
      completedClass = completedRow.className;
   }

   // update view
   let template = $('#viewTemplate').html();
   let html = Mustache.to_html(template, display.model);
   $('#view').html(html);

   // recheck the boxes that were checked
   for (let i = 0; i < checkedBoxes.length; ++i) {
      let checkBox = sessionBox(checkedBoxes[i].value);
      if (checkBox) {
         checkBox.checked = true;
      }
   }

   // reapply the style to the completed jobs row
   if (completedClass !== null) {
      document.getElementById("completed-row").className = completedClass;
   }

   // sync the state of the select-all box to match the newly sync'ed checkboxes
   syncSelectAll();

   // reset the opacity for the session elements
   Object.keys(opacityChangedSessions).forEach(session => {
      let checkBox = sessionBox(session);
      if (checkBox) {
         let parent = checkBox.parentElement;
         parent.style.opacity = "0.5";
      }
   });

   // clear opacity of sessions that are being operated on
   // that have just become suspended and uncheck their boxes
   for (let session of Object.keys(opacityChangedSessions)) {
      // look up the session object
      let modelSession = display.session(session);
      if (modelSession === null)
         continue;

      // if it's not running, it's been successfully suspended now.
      if (!modelSession.running) {
         let checkBox = sessionBox(session);
         if (checkBox) {
            checkBox.checked = false;
            let parent = checkBox.parentElement;
            parent.style.opacity = "1.0";
         }

         delete opacityChangedSessions[session];
      }
   };

   // initialize behaviors on new elements
   initBehavior();
}

// update the model 
function updateModel(type: ModelUpdate): void {
   
   cancelActiveUpdate();

   let timestamp = 0;
   if (type == ModelUpdate.UpdateResume) {
      // use timestamp of last received model when resuming
      if (display && display.model) {
         timestamp = display.model.timestamp;
      }
   }

   // check on the status request and restart if necessary
   if (statusXHR === null || statusXHR.readyState !== XMLHttpRequest.LOADING) {

      // record number of bytes observed so far
      let statusBytes = 0;

      // define the request to invoke status streaming
      statusXHR = new XMLHttpRequest();
      statusXHR.open('POST', 'job_launcher_rpc/status_stream');
      statusXHR.setRequestHeader("Content-Type", "application/json");
      statusXHR.onprogress = progress => {
         let result = statusXHR.responseText.substr(statusBytes);
         statusBytes = statusXHR.responseText.length;

         // if there's no display object to update, ignore this job status
         if (display === null)
            return;

         // split result into lines and parse each
         let dirty = false;
         let lines = result.split(/\r?\n/);
         for (let line of lines) {
            // ignore empty lines
            if (line.length < 1)
               continue;

            // parse the line
            let update: JobStatusUpdate = null;
            try {
               update = <JobStatusUpdate> JSON.parse(line);
            } catch(e) {
               console.log("Can't parse job status JSON '" + line + "'");
            }

            // if we successfully parsed the line, feed it into the model
            if (update !== null) {
               dirty = dirty || display.updateJobStatus(update);
            }
         }

         // if we dirtied the model, sync it to the display
         if (dirty) {
            syncViewToModel(display);
         }
      };
      statusXHR.send(JSON.stringify([
            "",  // no specific session
            "*", // all jobs
         ]
      ));
   }
   
   modelXHR = $.ajax("model?timestamp=" + timestamp, {
      
      success: function(model) {

         // convert to a display model
         display = new DisplayModel(model);

         // sync the view to the model
         syncViewToModel(display);

         // long poll for the model again
         if (!pageIsHidden())
            updateModel(ModelUpdate.UpdateResume);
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
               updateModel(ModelUpdate.UpdateResume);
            }
         }, 
         false
      );
   }
}

function getSessionObject(sessionId) {
   if (display.model) {
      return display.model.sessions.find(function(element) { return element.id === sessionId; });
   }
}

function getSelectedSessions(operation) {
   let sessionIds: string = "";
   let filtered: boolean = false;

   let checkedBoxes: NodeListOf<HTMLInputElement> = selectedSessionBoxes();

   for (let i = 0; i < checkedBoxes.length; ++i) {
      let sessionId = checkedBoxes[i].value;

      if (operation === "suspend") {
         // filter out sessions that are already suspended
         let session = getSessionObject(sessionId);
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

// global to track a session that we've allocated but hasn't launched
let pendingSession: NewSession = null;

// global to track what sessions have had their opacity changed
// we need this so we can properly restore it after a long poll
let opacityChangedSessions = {};

function launchEmptySession() {
   launchProjectSession(display.model.empty_project_id, "~");
}

function resumeSession(sessionId: string): void {
   // find the given session ID in the model
   let session = display.session(sessionId);
   if (session === null) {
      alert("No session '" + sessionId + "' found.");
      return;
   }

   $('#launcher-modal-title').text("Resume Session");
   $('#launcher-modal-ok').text("Resume Session");
   let modal = $("#launcher-modal");
   let launcher = launcherUi(document.getElementById("launcher-modal-body"), {
      default_name: session.display_name,
      launch_spec: session.launch_parameters,
      show_non_interactive_clusters: false
   });
   modal.modal('show');
   launchWhenConfirmed(launcher, session.id, session.project_id, session.working_dir);
}

function launchWhenConfirmed(launcher: LauncherUI, sessionId: string, projectId: string, workingDir: string): void {
   // remove any previous handlers for the click and establish our own
   $('#launcher-modal-ok').off();
   $('#launcher-modal-ok').on('click', evt => {

      // read the parameters for the launch; don't try to launch if we don't have any (this signals
      // that the user has requested an invalid configuration)
      let params = launcher.getLaunchSpec();
      if (params === null) {
         return;
      }

      let sessionLauncher = new SessionLauncher(params, display.model.username, projectId,
         workingDir);

      // close the dialog while we launch asynchronously
      let modal = $("#launcher-modal");
      modal.modal('hide');

      // launch/resume as appropriate
      let launchComplete = (newSession: NewSession) => { 
          // record the session as pending
          pendingSession = newSession;

          // trigger an full model refresh so that pending job status appears immediately
          updateModel(ModelUpdate.UpdateInitial);
      };

      if (sessionId === null) {
         sessionLauncher.launch(launchComplete);
      } else {
         sessionLauncher.relaunch(display.session(sessionId), launchComplete);
      }
   });
}

function launchProjectSession(projectId: string, workingDir: string) {
   // if the job launcher is disabled, launch sessions directly
   if (!display.model.launcher_sessions) {
      // allocate a new session URL...
      let request = $.ajax("new_session_url", {
         method: "POST",
         dataType: "json",
         contentType: "application/json",
         data: JSON.stringify(<NewSessionRequest>{
            project_id: projectId,
            working_directory: workingDir
         }),
         success: function(session: NewSession) {
            // .. and navigate there directly
            window.location.href = session.url; 
         },
         error: function(jqXHR, exception) {
            alert("Could not get new session URL.\n" +
                  jqXHR.statusText + ": " + exception);
         }
      });

      return;
   }

   // set the dialog title appropriately
   let title = "New R Session";
   let ok = "Start Session";
   let project = display.project(projectId);
   if (project !== null) {
      title = "New Project Session: " + project.name;
      ok = "Start Project";
   }
   $('#launcher-modal-title').text(title);
   $('#launcher-modal-ok').text(ok);
   
   // we're in launcher mode, so we'll need to prompt the user to select a
   // cluster and parameters
   let modal = $("#launcher-modal");
   let launcher = launcherUi(document.getElementById("launcher-modal-body"), {
      default_name: display.newSessionName(projectId),
      launch_spec: null,
      show_non_interactive_clusters: false
   });
   modal.modal('show');
   launchWhenConfirmed(launcher, null /* New session */, projectId, workingDir);
}

function performSessionOperation(operation: string) {
   let ret = getSelectedSessions(operation);
   let selectedSessions = ret[0];
   let filtered = ret[1];

   let operationString = "";
   let operationTitle = "";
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
         let notificationString = "Please select at least one session to " + operationString + ".";
         document.getElementById('no-sessions-modal-text').innerText = notificationString;
         $('#no-sessions-modal').modal("show");
      }
      return;
   }

   let confirmationString = "Are you sure you want to " + operationString + " all of the selected R sessions? ";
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
      let checkedBoxes: NodeListOf<HTMLInputElement> = selectedSessionBoxes();
      for (let i = 0; i < checkedBoxes.length; ++i) {
         let parentElement = checkedBoxes[i].parentElement;
         parentElement.style.opacity = "0.5";

         opacityChangedSessions[checkedBoxes[i].value] = true;
      }

      window.setTimeout(function() {
         for (let i = 0; i < checkedBoxes.length; ++i) {
            let checkBox = sessionBox(checkedBoxes[i].value);
            if (checkBox) {
               for (let j = 0; j < checkBox.parentElement.children.length; ++j) {
                  checkBox.parentElement.style.opacity = "1.0";
               }
            }
            delete opacityChangedSessions[checkedBoxes[i].value];
         }
       }, 30000);

      let request = $.ajax(operation + "_sessions?sessionIds=" + selectedSessions, {

         success: function() {
         },

         error: function(request, exception) {
            if (request.statusText !== "abort") {
               let operationError = "";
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

function applySelectAll() {
   let selected = $("#select-all").prop('checked');
   
   let sessions = allSessionBoxes();
   for (let i = 0; i < sessions.length; ++i) {
      sessions[i].checked = selected;
   }

   return true;
};

function toggleSelectAll() {
   var ele = $("#select-all");

   // invert state of select box
   ele.prop('checked', !ele.prop('checked'));

   // apply new state
   applySelectAll();
   return true;
}

// synchronize the state of the Select All checkbox with the individual session checkboxes
function syncSelectAll() {
   let all = true;
   let sessions = allSessionBoxes();
   for (let i = 0; i < sessions.length; ++i) {
      if (!sessions[i].checked) {
         all = false;
         break;
      }
   }
   $("#select-all").prop('checked', all);
   return true;
}

// initialization
$(document).ready(function(){
   // update the model (updateModel will call itslef
   // back to long poll for model changes)
   updateModel(ModelUpdate.UpdateInitial);
   
   // register for page visibilty changes to stop and 
   // restart long polling
   handlePageVisibilty();
});
