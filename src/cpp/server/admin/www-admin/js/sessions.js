
 function doSessionRequest(action, username, pid, confirmationMessage,
                           progressMessage, progressSubMessage, 
                           delayMs, fnCompleted) {
    withConfirmation(confirmationMessage, function(ok) {
      if (ok) {
        progress = showProgress(progressMessage, progressSubMessage);
        $.ajax({
            url: action + "-session?username=" + encodeURIComponent(username) +
                                  "&pid=" + encodeURIComponent(pid)
        }).always(function() {
           setTimeout(function() { 
              progress.dismiss(); 
              fnCompleted();
           }, delayMs); 
        });
      }
    });                      
  }
 
 function doSessionSuspend(username, pid, fnCompleted) {
    doSessionRequest(
      "suspend",
      username, 
      pid,
      "suspend the user's session?",
      "Requesting Suspend...",
      "Suspend may occur after a delay if the user's workspace is large",
      3000,
      fnCompleted);
 }
 
 function doSessionTerminate(username, pid, fnCompleted) {
    doSessionRequest(
      "terminate",
      username, 
      pid,
      "forcibly terminate the user's session? (the user may lose data " +
      "as a result)",
      "Terminating Session...",
      "",
      2000,
      fnCompleted);
 }
 
