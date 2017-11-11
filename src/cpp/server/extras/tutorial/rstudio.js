/*
 * rstudio.js
 *
 * Copyright (C) 2009-17 by RStudio, Inc.
 *
 */

var RStudio = (function () {

   var RStudio = function(iframe, origin, onReady, onCallback) {
      _iframe = iframe;
      _origin = origin;
      _ready = false;
      window.addEventListener("message", function(event) {
         var origin = event.origin || event.originalEvent.origin;
         if (origin !== _origin)
            return;
         if (event.data === "TutorialApiReady") {
            _ready = true;
            if (onReady !== undefined)
               onReady();
            return;
         }
         if (!_ready)
            return;
            
         if (onCallback !== undefined)
            onCallback(event.data);
      }, 
      false);
   };

   function isReady() {
      return _ready;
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
   
   function openFile(file, location) {
      _invoke("openFile", [file, location]);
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
   
   function createProjFromGit(repoUrl, projDir, parentDir) {
      _invoke("createProjFromGit", [repoUrl, projDir, parentDir]);
   }
     
   function _invoke(method, params) {
      _iframe.contentWindow.postMessage({
           type: "TutorialApi",
           method: method,
           params: params
        },
        _origin
     ); 
   }
  
   var _iframe = null;
   var _origin = null;
   var _ready = false;
   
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
      createProjFromGit: createProjFromGit
   };

   return RStudio;

})();



