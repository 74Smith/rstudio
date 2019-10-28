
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

function doLockUser(username) {
   withConfirmation("lock the user and prevent them from signing in to RStudio?", function(ok) {
      if (ok) {
         $.ajax({
            url: "lock-user",
            method: "POST",
            data: JSON.stringify({username: username}),
            success: function (response) {
               if (response.result.error) {
                  bootbox.alert("Failed to lock user: " + response.result.error);
               }
               else {
                  location.reload();
               }
            }
         }); 
      }
   });
}

function doUnlockUser(username) {
   withConfirmation("unlock the user and allow them to sign in to RStudio?", function(ok) {
      if (ok) {
         $.ajax({
            url: "unlock-user",
            method: "POST",
            data: JSON.stringify({username: username}),
            success: function (response) {
               if (response.result.error) {
                  bootbox.alert("Failed to unlock user: " + response.result.error);
               }
               else {
                  location.reload();
               }
            }
         }); 
      }
   });
}

function getLicenseUsage(fnCompleted) {
   $.ajax({
      url: "license-usage",
      success: function (response) {
         fnCompleted(response);
      }
   }); 
}

function updateLicenseUsage() {
   getLicenseUsage(function(result) {

      var obj = JSON.parse(result);
      var currentSessions = obj.currentSessions;
      var currentUsers = obj.currentUsers;
      var maxUsers = obj.maxUsers;
      var maxSessions = obj.maxSessions;

      // do nothing if we have unlimited licensing
      if (maxSessions === 0 && maxUsers === 0)
         return;

      var licenseStr = "License usage: ";
      if (maxUsers > 0)
      {
         licenseStr += currentUsers.toString() + "/" + maxUsers.toString() + " users";
         if (maxSessions > 0)
         {
            licenseStr += ", ";
         }
      }

      if (maxSessions > 0)
      {
         licenseStr += currentSessions.toString() + "/" + maxSessions.toString() + " sessions";
      }

      // set the license string and make it visible
      $("#licenseInfo").text(licenseStr);
      $("#licenseInfo").show();
   });
}
