 
 function withConfirmation(action, onConfirm) {
   bootbox.animate(false);
   bootbox.confirm("Are you sure you want to " + action + "?",
                   "No", "Yes", onConfirm)
 }
 
 function doSessionSuspend(username, fnCompleted) {
    withConfirmation("suspend the user's session", function(ok) {
      progress = showProgress('Suspending session...');
      setTimeout(function() { 
        progress.dismiss(); 
        fnCompleted();
      }, 2000);
    });
 }
 
 function doSessionTerminate(username, fnCompleted) {
    withConfirmation("terminate the user's session", function(ok) {
       progress = showProgress('Terminating session...');
       setTimeout(function() { 
         progress.dismiss(); 
         fnCompleted();
       }, 2000);
    });
 }
 
 function doSessionImpersonate(username, fnCompleted) {
    withConfirmation("login as the user and assume control " +
                     "of their session", function(ok) {
      if (ok) {
        window.location.href = "../../auth-login-as-user?username=" +
                               encodeURIComponent(username);
      }
    });
 }