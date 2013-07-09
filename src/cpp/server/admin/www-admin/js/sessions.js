 
 function withConfirmation(action, onConfirm) {
   bootbox.confirm("Are you sure you want to " + action + "?",
                   "No", "Yes", onConfirm)
 }
 
 function doSessionSuspend(username) {
    withConfirmation("suspend the user's session", function(ok) {
      
    });
 }
 
 function doSessionTerminate(username) {
    withConfirmation("terminate the user's session", function(ok) {
      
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