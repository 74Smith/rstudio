
 function doSessionRequest(action, username, confirmationMessage,
                           progressMessage, progressSubMessage, 
                           delayMs, fnCompleted) {
    withConfirmation(confirmationMessage, function(ok) {
      if (ok) {
        progress = showProgress(progressMessage, progressSubMessage);
        $.ajax({
            url: action + "-session?username=" + encodeURIComponent(username)
        }).always(function() {
           setTimeout(function() { 
              progress.dismiss(); 
              fnCompleted();
           }, delayMs); 
        });
      }
    });                      
  }
 
 function doSessionSuspend(username, fnCompleted) {
    doSessionRequest(
      "suspend",
      username, 
      "suspend the user's session?",
      "Requesting Suspend...",
      "Suspend may occur after a delay if the user's workspace is large",
      3000,
      fnCompleted);
 }
 
 function doSessionTerminate(username, fnCompleted) {
    doSessionRequest(
      "terminate",
      username, 
      "forcibly terminate the user's session? (the user may lose data " +
      "as a result)",
      "Terminating Session...",
      "",
      2000,
      fnCompleted);
 }
 
 function doSessionImpersonate(username, fnCompleted) {
    withConfirmation("login as the user and assume control " +
                     "of their session?", function(ok) {
      if (ok) {
        window.location.href = "../../auth-login-as-user?username=" +
                               encodeURIComponent(username);
      }
    });
 }