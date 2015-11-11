/*
 * rstudio.js
 *
 * Copyright (C) 2009-15 by RStudio, Inc.
 *
 */

var RStudio = (function () {

   var RStudio = function(iframe, origin) {
      _iframe = iframe;
      _origin = origin;
   };
   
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
   
   function helpTopic(topic) {
      _invoke("helpTopic", [topic]);
   }
   
   function helpDoc(doc) {
      _invoke("helpDoc", [doc]);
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
   
   RStudio.prototype = {
      constructor: RStudio,
      consoleInput: consoleInput,
      consoleClear: consoleClear,
      executeR: executeR,
      consoleMaximize: consoleMaximize,
      helpTopic: helpTopic,
      helpDoc: helpDoc
   };

   return RStudio;

})();



