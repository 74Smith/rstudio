/*
 * rstudio.js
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

var RStudio = (function () {

   var RStudio = function(iframe, origin, onReady, onCallback) {

     function event_handler(event) {
        var origin = event.origin || event.originalEvent.origin;
        if (origin !== _origin)
          return;
        if (event.data === "TutorialApiReady") {
          _ready = true;
          if (onReady !== undefined)
            onReady();
          _invoke("hostReady", [window.location.href]);
          return;
        }
        if (!_ready)
          return;

        if (onCallback !== undefined)
          onCallback(event.data);
      }

      _iframe = iframe;
      _origin = origin;
      _ready = false;
      _event_handler = event_handler;

      window.addEventListener("message", _event_handler, false);
   };
   
   function isReady() {
      return _ready;
   }
   
   function cleanUp() {
     window.removeEventListener("message", _event_handler, false);
   }
   
   function consoleInput(code) {
      _invoke("consoleInput", [code]);
   }
   
   function consoleClear() {
      _invoke("consoleClear", []);
   }
   
   function consoleMaximize() {
      _invoke("consoleMaximize", []);
   }
   
   function executeR(code) {
      _invoke("executeR", [code]);
   }
   
   function openFile(file, location, callerID) {
      _invoke("openFile", [file, location, callerID]);
   }
   
   function helpTopic(topic) {
      _invoke("helpTopic", [topic]);
   }

   function helpDoc(doc) {
      _invoke("helpDoc", [doc]);
   }
   
   function saveAllSourceDocs() {
      _invoke("saveAllSourceDocs", []);
   }
   
   function quitSession(allowCancel) {
      _invoke("quitSession", [allowCancel]);
   }
   
   function createProjFromGit(repoUrl, projDir, parentDir, callerID) {
      _invoke("createProjFromGit", [repoUrl, projDir, parentDir, callerID]);
   }

   function createNewProj(projDir, parentDir, createRepo, callerID) {
      _invoke("createNewProj", [projDir, parentDir, createRepo ? "true" : "false", callerID]);
   }

   function openProj(projFile, callerID) {
      _invoke("openProj", [projFile, callerID]);
   }

   function getState(callerID) {
      _invoke("getState", [callerID]);
   }

   function _invoke(method, params) {
      _iframe.contentWindow.postMessage({
         type: "TutorialApi",
         method: method,
         params: params
      }, _origin );
   }
  
   var _iframe = null;
   var _origin = null;
   var _ready = false;
   var _event_handler = null;
   
   RStudio.prototype = {
      constructor: RStudio,
      consoleInput: consoleInput,
      consoleClear: consoleClear,
      consoleMaximize: consoleMaximize,
      executeR: executeR,
      openFile: openFile,
      helpTopic: helpTopic,
      helpDoc: helpDoc,
      saveAllSourceDocs: saveAllSourceDocs,
      quitSession: quitSession,
      createProjFromGit: createProjFromGit,
      createNewProj: createNewProj,
      openProj: openProj,
      getState: getState,
      cleanUp: cleanUp
   };

   return RStudio;

})();
