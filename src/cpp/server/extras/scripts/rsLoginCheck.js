var sCheckInProgress = false;
var sDialogVisible = false;
var sLastSessionStatus = null;
var sLoggedOut = false;
var sCSRFToken = null;

function rs_openLoginTab()
{
   window.open('/', 'rs_login');
}

function rs_navigateToWorkbench()
{
   window.location.assign('/');
}

function rs_showLoggedOutDialog()
{
   sLoggedOut = true;
   rs_showSessionDialog("RStudio Workbench: login required", "Login expired or signed out from another window.<br>Select 'Login' for a new login tab. Return here to resume session.", "Login", rs_openLoginTab);
}

function rs_showSessionExitDialog(sessionStatus)
{
   rs_showSessionDialog("RStudio Workbench Session Exited", "Session status: " + sessionStatus, "Return to RStudio", rs_navigateToWorkbench);
}

function rs_hideSessionDialog()
{
  if (!sDialogVisible)
    return;

  var dialogElem = document.getElementById("rs_session_dialog");
  if (dialogElem != null)
     dialogElem.parentNode.removeChild(dialogElem);
  sDialogVisible = false;
}

function rs_showSessionDialog(hdr, msg, actionName, actionFunc)
{
  if (sDialogVisible)
     return;

  var div = document.createElement('div');
  div.setAttribute("id", "rs_session_dialog");
  div.style.cssText = 'position:fixed;width:100%;height:100%;left:0;top:0;z-index:3000;background:rgba(0,0,0,0.5);display:flex;justify-content:center;align-items:center;font-family:Lato, sans-serif;';
  div.innerHTML = "<div style='width: 75%; height: 20%; background: rgba(257,258,259,1.0); color: #000; border: 5px solid #ffffff; text-align: center;  padding-top: 2.5%'>" +
                  "<style type='text/css'>.rs-button { cursor: pointer; border-radius: 4px; border: 0; background-color: #4c83b6; color: #f7f8f9; font-size: 135%; padding-left: 10px; padding-right: 10px; height: 30px; verticle-align: middle; }</style>" +
                     "<p style='color:#4c83b6; font-size: 180%;'>" + hdr + "</p><p style='font-size: 130%; font-weight: regular'>" + msg + "</p>" +
                    "<button id='rs_action_button' class='rs-button'>" + actionName + "</button>&nbsp;" +
                "<button id='rs_dismiss_button' class='rs-button'>Dismiss</button>";
                  "</div>";
  document.body.appendChild(div);
  var actionButton = document.getElementById('rs_action_button');
  actionButton.addEventListener('click', actionFunc);
  var dismissButton = document.getElementById('rs_dismiss_button');
  dismissButton.addEventListener('click', rs_hideSessionDialog);
  sDialogVisible = true;
}

function rs_checkConnectionRequest()
{
  var xhr = new XMLHttpRequest();

  xhr.onreadystatechange = function() {
    if (xhr.readyState == 4) {
      sCheckInProgress = false;
      if (xhr.status == 200) {
        var res = JSON.parse(xhr.responseText);
        if (res.result)
        {
          if (sLastSessionStatus != res.status || sLoggedOut)
          {
            sLoggedOut = false;
            rs_hideSessionDialog();
            if (res.status != "Running")
               rs_showSessionExitDialog(res.status);
            sLastSessionStatus = res.status;
          }
        }
        else
        {
          if (sLastSessionStatus != "Quit" || sLoggedOut)
          {
             rs_hideSessionDialog();
             // No job was found for the session so displaying quit
             rs_showSessionExitDialog("Quit");
          }
          sLoggedOut = false;
          sLastSessionStatus = "Quit";
        }
      }
      else if (xhr.status == 401) {
         rs_showLoggedOutDialog();
      }
      else {
         console.log("Connection check status not ok: " + xhr.status + " : " + xhr.statusText + ":\n" + xhr.responseText);
      }
    }
  };

  //var url = window.location.protocol + "://" + window.location.host + '/job_launcher_rpc/session_status';
  var url = '/job_launcher_rpc/session_status';

  sCheckInProgress = true;
  xhr.open("POST", url, true);
  xhr.setRequestHeader("Content-Type", "application/json;charset=UTF-8");
  xhr.setRequestHeader("X-RS-CSRF-Token", sCSRFToken);
  var path = window.location.pathname;
  var sessionId = path.substring(path.length - 9);
  sessionId = sessionId.substring(0, sessionId.length - 1);

  var jsonBody = JSON.stringify({ "method": "session_status", "params": [ sessionId ] });
  xhr.send(jsonBody);
}

function rs_initTimer()
{
  var rs_checkTimer = setInterval(rs_checkConnectionRequest, 5000);
}

function rs_loginCheckInit()
{
  var xhr = new XMLHttpRequest();
  var path = window.location.pathname;
  // remove session id and add on workspaces session id and path to homepage request (more direct than requesting / and following the 302 redirect)
  //var url = path.substring(0, path.length - 9) + "3c286bd3/workspaces/"
  var url = "/";

  xhr.onreadystatechange = function() {
    if (xhr.readyState == 4) {
      if (xhr.status == 200) {
        var txt = xhr.responseText;
        var pattern = '<meta name="rs-csrf-token" content=';
        var ix = txt.indexOf(pattern);
        if (ix == -1)
          console.log("Pattern not found for csrf token");
        else
        {
          var startIx = ix + pattern.length + 1;
          var endIx = txt.indexOf('"', startIx);
          if (endIx == -1)
             console.log("End of pattern not found for csrf token in: " + pattern + " at: " + startIx);
          else
          {
            sCSRFToken = txt.substring(startIx, endIx);
            rs_initTimer();
          }
        }
      }
      else
        console.log("Error response from workspaces request for csrf token: " + xhr.status + ": " + xhr.responseText);
    }
  }
  xhr.open("GET", url, true);
  xhr.send();
}

rs_loginCheckInit();

