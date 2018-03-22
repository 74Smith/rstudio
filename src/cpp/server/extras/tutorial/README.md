
# RStudio Tutorial API

## Overview

This document describes the RStudio Tutorial API, which provides an interface for driving automated interactions with the RStudio IDE from a self-paced education environment. The Tutorial API assumes that RStudio is hosted within an `<iframe>` with the tutorial content surrounding it (e.g. in a sidebar).

The API supports a variety of interactions with the IDE including typing console input, opening source files, showing help topics, and executing arbitrary R code.

This document describes the basic workings of the Tutorial API. Note that the examples provided will assume the following regarding the domains utilized:

- The main host page is served from domain <http://localhost:8080>
- The RStudio IDE is served from domain <http://localhost:8787>

## Configuration

In order for RStudio to be hosted in an iframe, you must add the following to the server config file at **/etc/rstudio/rserver.conf**:

```ini
www-frame-origin=http://localhost:8080
```
If the `www-frame-origin` option is set to `none`, `same`, or `any` instead of a URI, you must add the following setting to **/etc/rstudio/rsession.conf**:

```ini
tutorial-api-client-origin=http://localhost:8080
```

The RStudio Tutorial API is not enabled by default. To enable it you should add the following entries to the config file at **/etc/rstudio/rsession.conf**:

```ini
tutorial-api-enabled=1
```
The API may optionally notify the parent of certain events in the IDE. To enable these, pass a callback taking one argument to the **RStudio** object constructor and add the following to the config file at **/etc/rstudio/rsession.conf**:

```ini
tutorial-api-parent-notify-enabled=1
```

## Interface

You can access the Tutorial API by including [rstudio.js](rstudio.js) within your host page. This will enable you to instantiate an **RStudio** object that has a connection to the RStudio IDE within an iframe. For example, if the IDE were hosted in an iframe as follows:

```html
<iframe id="rstudio" src="http://localhost:8787"></iframe>
```

Then you would instantiate an RStudio object as follows:

```js
var RStudio = new RStudio(document.getElementById("rstudio"), 
                          "http://localhost:8787",
                          function() { // onReady callback
                             console.log("API is ready!");
                          },
                          function(callbackEvent) { // parent-notify callback
                             console.log(callbackEvent);
                          });
```

The third argument is a callback that will be invoked once the RStudio API is ready to be called (i.e. once the IDE has loaded). Note that you should be sure to instantiate this object before the iframe containing the IDE is fully loaded (if you don't then you might miss the onReady callback). The best way to do this is to either:

1. Create the object immediately after defining the iframe within the host page; or

2. More conservatively, create the iframe, then create the object, then provide the src to the iframe (this is however almost certainly not necessary and #1 should suffice). 

The fourth argument is a callback that will be invoked when certain events described below in **Parent Callbacks** are emitted by the IDE. These are only emitted if `tutorial-api-parent-notify-enabled=1` was set as described earlier.

### Methods

Methods are asynchronous and do not directly return a result.

If **Report Result** is **true** below then that API will attempt to invoke a **success** or **error** callback when it completes, but this is never guaranteed.

Methods which report a result take an optional final string parameter **callerID** which will be returned in both success and error callbacks. This can be used to correlate calls and responses.

The **RStudio** object supports the following methods:

| Method | Description | Reports Result |
|---|---|---|
| `isReady()` | Is the RStudio API available yet? (has the IDE loaded) | No |
| `consoleInput(code)` | Type input in the R console and execute it. | No |
| `consoleClear()`| Clear all previous input and output from the console. | No |
| `consoleMaximize()` | Maximize the console so it occupies the full height of the IDE. | No |
| `executeR(code)` | Execute arbitrary R code within the global environment. | No |
| `openFile(file, location)` | Open the specified source file and (optionally) navigate it to a specific location. The `location` parameter can either be a line number (e.g. `42`) or a regular expression delimited by `/` (e.g. `/foo/`). | No |
| `helpTopic(topic)` | Navigate the help pane to a topic. The topic should be a namespace qualified reference to package documentation (e.g. `graphics::plot`). Note that help topics defined within the base package do not need qualification. | No |
| `helpDoc(doc)` | Show a markdown (.md) or R Markdown (.Rmd) document within the help pane. | No |
| `saveAllSourceDocs()`| Save all unsaved source documents. | No |
| `quitSession()` | Quit session. User cannot cancel but is prompted to save files and workspace if needed. | No |
| `createProjFromGit(repoUrl, projDir, parentDir, [callerID])` | Clone a project from Git and open it. | Yes |
| `createNewProj(projDir, parentDir, createRepo, [callerID])` | Create and open a new project. | Yes |
| `openProj(projFile, [callerID])` | Open an existing project. | Yes |
| `getState([callerID])` | Request info on current RStudio IDE state. | Yes |

#### Example Calls
```
createProjFromGit('https://github.com/rstudio/rstudioapi', 'rstudioapi', '~/R', 'abcd');
createProjFromGit('https://github.com/rstudio/rstudioapi', 'rstudioapi', '~/R' /*no callerID*/);
createNewProj('abc', '~/R', false, 'abcd');
openProj('~/myproj', 'abcd');
openProj('~/myproj/test.Rproj');
getState('abcd');
getState();
```
### Parent Callbacks

The callback returns JSON. The format of the JSON is shown below. The following are examples of calls that trigger callbacks. The `fileSave` callback is generated by RStudio automatically and doesn't correspond to an API call.

| Method | Description | Example payload |
|---|---|---|
| fileSave | contents of a file loaded in RStudio IDE were saved (including auto-save of content and/or metadata) | {"message": "fileSave"} |
| getState | response from `getState` | See examples below |
| error | a prior API call failed | {"message": "error", "api": "createProjFromGit", "result": "access denied", "callerID": "abcd"} |
| success | a prior API call succeeded | {"message": "success", "api": "createProjFromGit", "callerID": "abcd"} |

### getState

The `getState()` method returns the path to the currently loaded .Rproj (if any) and any git remotes.

The results come via the callback.

####Project and remotes:

```
{
  "message": "getState",
  "callerID": "abcd",
  "project": "~/aaa/aaa.Rproj",
  "remotes": [
    {
      "active": true,
      "remote": "origin",
      "type": "fetch",
      "url": "https://github.com/gtritchie/aaa"
    },
    {
      "active": true,
      "remote": "origin",
      "type": "push",
      "url": "https://github.com/gtritchie/aaa"
    }
  ]
}

```
####Project and no remotes:
```
{
  "message": "getState",
  "callerID": "abcd",
  "project": "~/localproj/localproj.Rproj",
  "remotes": []
}
```

####No project and no remotes:
```
{
  "message": "getState",
  "callerID": "abcd",
  "project": null,
  "remotes": []
}
```

## Demo

The file [demo.htm](demo.htm) includes a fully functional demonstration of the Tutorial API. Assuming you are running the RStudio IDE at <http://localhost:8787> you can try the demo by:

1. Adding the `tutorial-api-enabled` and `tutorial-api-parent-notify-enabled` options to the **/etc/rstudio/rsession.conf** file as described above.

2. Adding the `www-frame-origin` option to the **/etc/rstudio/rserver.conf** file as described above.

3. Changing to the working directory of [demo.htm](demo.htm) within a terminal and then running a local web server:

    python -m SimpleHTTPServer 8080

4. Loading the demo in a browser via the URL <http://localhost:8080>

