
function showProgress(message, subMessage) {
   
   if (subMessage)
     subMessage = '<div style="margin-top: .5em;" class="text-info"><i class="icon-info-sign"></i>&nbsp;' + subMessage + '</div>';      
   else
     subMessage = ''
   progressDiv = $('<div class="modal hide" data-backdrop="static" data-keyboard="false"><div class="modal-header"><h4>' + message + '</h4>' + subMessage + '</div><div class="modal-body"><div class="progress progress-striped active"><div class="bar" style="width: 100%;"></div></div></div></div>');
    
   progressDiv.modal();
  
   return {
      dismiss: function () { 
         $(progressDiv).modal('hide').remove(); 
      }
   };
}

 
function withConfirmation(action, onConfirm) {
   bootbox.animate(false);
   bootbox.confirm("Are you sure you want to " + action,
                   "No", "Yes", onConfirm)
 }
 

function doSessionImpersonate(username, pid, sessionId, fnCompleted) {
   withConfirmation("login as the user and assume control " +
                     "of their session?", function(ok) {
      if (ok) {
        window.location.href = "../auth-login-as-user?username=" +
                               encodeURIComponent(username) + "&pid=" +
                               encodeURIComponent(pid) + "&sessionId=" +
                               encodeURIComponent(sessionId);
      }
   });
}
