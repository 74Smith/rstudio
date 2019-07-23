
 function doSessionRequest(action, username, pid, sessionId, workbench, confirmationMessage,
                           progressMessage, progressSubMessage, 
                           delayMs, fnCompleted) {
    withConfirmation(confirmationMessage, function(ok) {
      if (ok) {
        progress = showProgress(progressMessage, progressSubMessage);
        $.ajax({
            url: action + "-session?username=" + encodeURIComponent(username) +
                                  "&pid=" + encodeURIComponent(pid) +
                                  "&sessionId=" + encodeURIComponent(sessionId) +
                                  "&workbench=" + encodeURIComponent(workbench)
        }).always(function() {
           setTimeout(function() { 
              progress.dismiss(); 
              fnCompleted();
           }, delayMs); 
        });
      }
    });                      
  }
 
 function doSessionSuspend(username, pid, sessionId, workbench, fnCompleted) {
    doSessionRequest(
      "suspend",
      username, 
      pid,
      sessionId,
      workbench,
      "suspend the user's session?",
      "Requesting Suspend...",
      "Suspend may occur after a delay if the user's workspace is large",
      3000,
      fnCompleted);
 }
 
 function doSessionTerminate(username, pid, sessionId, workbench, fnCompleted) {
    doSessionRequest(
      "terminate",
      username, 
      pid,
      sessionId,
      workbench,
      "forcibly terminate the user's session? (the user may lose data " +
      "as a result)",
      "Terminating Session...",
      "",
      2000,
      fnCompleted);
 }

 function getLicenseUsage(fnCompleted) {
    $.ajax({
       url: "license-usage",
       success: function (response) {
          fnCompleted(response);
       }
    }); 
 }

 function getSessionUtilization(username, sessionId, fnCompleted) {
    $.ajax({
       url: "session-utilization?username=" + encodeURIComponent(username) +
               "&sessionId=" + encodeURIComponent(sessionId),
       success: function (response) {
          fnCompleted(response, sessionId);
       }
    });     
 }
