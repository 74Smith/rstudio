 
 function withConfirmation(action, onConfirm) {
   bootbox.animate(false);
   bootbox.confirm("Are you sure you want to " + action + "?",
                   "No", "Yes", onConfirm)
 }
 
 function doSessionSuspend(username) {
    withConfirmation("suspend the user's session", function(ok) {
      progress = showProgress('Suspending session...');
      setTimeout(function() { progress.dismiss(); }, 2000);
    });
 }
 
 function doSessionTerminate(username) {
    withConfirmation("terminate the user's session", function(ok) {
       progress = showProgress('Terminating session...');
       setTimeout(function() { progress.dismiss(); }, 2000);
    });
 }
 
 function doSessionImpersonate(username) {
    withConfirmation("login as the user and assume control " +
                     "of their session", function(ok) {
      if (ok) {
        window.location.href = "../../auth-login-as-user?username=" +
                               encodeURIComponent(username);
      }
    });
 }