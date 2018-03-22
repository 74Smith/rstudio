/*
 * ApplicationTutorialApiPro.java
 *
 * Copyright (C) 2009-18 by RStudio, Inc.
 *
 * Unless you have received this program directly from RStudio pursuant
 * to the terms of a commercial license agreement with RStudio, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

package org.rstudio.studio.client.application;

import com.google.gwt.core.client.JsArray;
import org.rstudio.core.client.Debug;
import org.rstudio.core.client.FilePosition;
import org.rstudio.core.client.StringUtil;
import org.rstudio.core.client.dom.PostMessageEvent;
import org.rstudio.core.client.files.FileSystemItem;
import org.rstudio.studio.client.application.events.EventBus;
import org.rstudio.studio.client.application.model.ApplicationServerOperations;
import org.rstudio.studio.client.application.model.TutorialApiCallContext;
import org.rstudio.studio.client.common.FilePathUtils;
import org.rstudio.studio.client.common.SimpleRequestCallback;
import org.rstudio.studio.client.common.codetools.RCompletionType;
import org.rstudio.studio.client.common.filetypes.FileTypeRegistry;
import org.rstudio.studio.client.common.filetypes.TextFileType;
import org.rstudio.studio.client.common.filetypes.events.OpenPresentationSourceFileEvent;
import org.rstudio.studio.client.common.vcs.GitServerOperations;
import org.rstudio.studio.client.common.vcs.RemotesInfo;
import org.rstudio.studio.client.common.vcs.VCSConstants;
import org.rstudio.studio.client.projects.events.NewProjectFolderEvent;
import org.rstudio.studio.client.projects.events.NewProjectFromVcsEvent;
import org.rstudio.studio.client.projects.events.SwitchToProjectEvent;
import org.rstudio.studio.client.server.ServerError;
import org.rstudio.studio.client.server.ServerRequestCallback;
import org.rstudio.studio.client.server.VoidServerRequestCallback;
import org.rstudio.studio.client.workbench.WorkbenchContext;
import org.rstudio.studio.client.workbench.commands.Commands;
import org.rstudio.studio.client.workbench.events.SessionInitEvent;
import org.rstudio.studio.client.workbench.model.Session;
import org.rstudio.studio.client.workbench.model.SessionInfo;
import org.rstudio.studio.client.workbench.model.WorkbenchServerOperations;
import org.rstudio.studio.client.workbench.views.console.events.SendToConsoleEvent;
import org.rstudio.studio.client.workbench.views.help.events.ShowHelpEvent;
import org.rstudio.studio.client.workbench.views.source.events.SourceFileSavedEvent;

import com.google.gwt.core.client.JavaScriptObject;
import com.google.gwt.core.client.JsArrayString;
import com.google.gwt.http.client.URL;
import com.google.inject.Inject;
import com.google.inject.Provider;
import com.google.inject.Singleton;

@Singleton
public class ApplicationTutorialApiPro extends ApplicationTutorialApi
{
   @Inject
   ApplicationTutorialApiPro(final Session session,
                             EventBus eventBus, 
                             Commands commands,
                             WorkbenchServerOperations server,
                             ApplicationServerOperations appServer,
                             GitServerOperations gitServer,
                             Provider<WorkbenchContext> pWorkbenchContext,
                             Provider<FileTypeRegistry> pFileTypeRegistry)
   {
      session_ = session;
      eventBus_ = eventBus;
      commands_ = commands;
      server_ = server;
      pWorkbenchContext_ = pWorkbenchContext;
      pFileTypeRegistry_ = pFileTypeRegistry;
      appServer_ = appServer;
      gitServer_ = gitServer;
      
      eventBus_.addHandler(SessionInitEvent.TYPE, (SessionInitEvent) -> {
         try
         {
            // check for tutorial api
            SessionInfo sessionInfo = session.getSessionInfo();
            if (sessionInfo.getTutorialApiAvailable())
            {
               // if we have an origin defined then use postMessage API
               String clientOrigin = sessionInfo.getTutorialApiClientOrigin();
               if (clientOrigin != null)
               {
                  exportPostMessageApi(clientOrigin);
                  
                  // Optional SendMessage to parent frame
                  if (sessionInfo.getTutorialApiParentNotifyAvailable())
                  {
                     eventBus_.addHandler(ApplicationTutorialEvent.TYPE,
                                          (ApplicationTutorialEvent event) -> {
                        messageToParent(event.getData(), clientOrigin);
                     });
                     eventBus_.addHandler(AppStateTutorialEventPro.TYPE,
                           (AppStateTutorialEventPro event) -> {
                              messageToParent(event.getData(), clientOrigin);
                           });
                     eventBus_.addHandler(SourceFileSavedEvent.TYPE, (SourceFileSavedEvent) -> {
                        messageToParent(
                              new ApplicationTutorialEvent(ApplicationTutorialEvent.FILE_SAVE).getData(),
                              clientOrigin);
                     });
                  }
               }
               else 
               {
                  exportJsApi();
               }
            }
         
         }
         catch(Exception ex)
         {
            Debug.logException(ex);
         }
      });
   }
   
   private native void messageToParent(ApplicationTutorialEvent.Data message,
                                             String clientOrigin) /*-{
      var str = JSON.stringify(message);
      $wnd.parent.postMessage(str, clientOrigin);
   }-*/;
   
   private native void messageToParent(AppStateTutorialEventPro.Data message,
                                             String clientOrigin) /*-{
      var str = JSON.stringify(message);
      $wnd.parent.postMessage(str, clientOrigin);
   }-*/;
   
   private native void exportJsApi() /*-{
      
      var thiz = this;
        
      $wnd.RStudio = (function () {
         return {
            consoleInput: $entry(function(code) {
               thiz.@org.rstudio.studio.client.application.ApplicationTutorialApiPro::consoleInput(Ljava/lang/String;)(code);
            }),
            consoleClear: $entry(function() {
               thiz.@org.rstudio.studio.client.application.ApplicationTutorialApiPro::consoleClear()();
            }),
            consoleMaximize: $entry(function() {
               thiz.@org.rstudio.studio.client.application.ApplicationTutorialApiPro::consoleMaximize()();
            }),
            executeR: $entry(function(code) {
               thiz.@org.rstudio.studio.client.application.ApplicationTutorialApiPro::executeR(Ljava/lang/String;)(code);
            }),
            openFile: $entry(function(file, location) {
               thiz.@org.rstudio.studio.client.application.ApplicationTutorialApiPro::openFile(Ljava/lang/String;Ljava/lang/String;)(file, location);
            }),
            helpTopic: $entry(function(topic) {
               thiz.@org.rstudio.studio.client.application.ApplicationTutorialApiPro::helpTopic(Ljava/lang/String;)(topic);
            }),
            helpDoc: $entry(function(doc) {
               thiz.@org.rstudio.studio.client.application.ApplicationTutorialApiPro::helpDoc(Ljava/lang/String;)(doc);
            }),
            saveAllSourceDocs: $entry(function() {
               thiz.@org.rstudio.studio.client.application.ApplicationTutorialApiPro::saveAllSourceDocs()();
            }),
            quitSession: $entry(function() {
               thiz.@org.rstudio.studio.client.application.ApplicationTutorialApiPro::quitSession()();
            }),
            createProjFromGit: $entry(function(repoUrl, projDir, parentDir, callerID) {
               thiz.@org.rstudio.studio.client.application.ApplicationTutorialApiPro::createProjFromGit(Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;)(repoUrl, projDir, parentDir, callerID);
            }),
            createNewProj: $entry(function(projDir, parentDir, createRepo, callerID) {
               thiz.@org.rstudio.studio.client.application.ApplicationTutorialApiPro::createNewProj(Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;)(projDir, parentDir, createRepo, callerID);
            }),
            openProj: $entry(function(projFile, callerID) {
               thiz.@org.rstudio.studio.client.application.ApplicationTutorialApiPro::openProj(Ljava/lang/String;Ljava/lang/String;)(projFile, callerID);
            }),
            getState: $entry(function(callerID) {
               thiz.@org.rstudio.studio.client.application.ApplicationTutorialApiPro::getState(Ljava/lang/String;)(callerID)
            })
         };
      
      })();  
     
   }-*/;
   
   private native void exportPostMessageApi(String clientOrigin) /*-{
   
      var thiz = this;
   
      $wnd.addEventListener(
         "message",
         $entry(function(e) {    
            if (e.origin !== clientOrigin)
               return;
            if (typeof e.data != 'object')
               return;
            if (e.data.type !== 'TutorialApi')
               return;
            thiz.@org.rstudio.studio.client.application.ApplicationTutorialApiPro::onMessage(Lcom/google/gwt/core/client/JavaScriptObject;)(e);
         }),
         true);
   
      // post a message to the parent indicating the API is ready
      $wnd.parent.postMessage('TutorialApiReady', clientOrigin); 
   
   }-*/;
   
   private void onMessage(JavaScriptObject e)
   {
      PostMessageEvent event = e.cast();
      RStudioApiMessage message = event.getData();
      JsArrayString params = message.getParams();
      if (message.getMethod().equals("consoleInput"))
         consoleInput(params.get(0));
      else if (message.getMethod().equals("consoleClear"))
         consoleClear();
      else if (message.getMethod().equals("consoleMaximize"))
         consoleMaximize();
      else if (message.getMethod().equals("executeR"))
         executeR(params.get(0));
      else if (message.getMethod().equals("openFile"))
         openFile(params.get(0), params.get(1));
      else if (message.getMethod().equals("helpTopic"))
         helpTopic(params.get(0));
      else if (message.getMethod().equals("helpDoc"))
         helpDoc(params.get(0));
      else if (message.getMethod().equals("saveAllSourceDocs"))
         saveAllSourceDocs();
      else if (message.getMethod().equals("quitSession"))
         quitSession();
      else if (message.getMethod().equals("createProjFromGit"))
         createProjFromGit(params.get(0), params.get(1), params.get(2), params.get(3));
      else if (message.getMethod().equals("createNewProj"))
         createNewProj(params.get(0), params.get(1), params.get(2), params.get(3));
      else if (message.getMethod().equals("openProj"))
         openProj(params.get(0), params.get(1));
      else if (message.getMethod().equals("getState"))
         getState(params.get(0));
   }
   
   private void consoleInput(String code)
   {
      eventBus_.fireEvent(new SendToConsoleEvent(code, true, false, true));
   }
   
   private void consoleClear()
   {
      commands_.consoleClear().execute();
   }
   
   private void consoleMaximize()
   {
      commands_.maximizeConsole().execute();
   }
   
   private void executeR(String code)
   {
      server_.executeCode(code, new VoidServerRequestCallback());
   }
   
   private void openFile(String file, String location)
   {
      // normalize path
      FileSystemItem fsi = FileSystemItem.createFile(normalizePath(file));
      TextFileType fileType = pFileTypeRegistry_.get().getTextTypeForFile(fsi); 
      
      // check for a file position and/or pattern
      FilePosition pos = null;
      String pattern = null;
      if (!StringUtil.isNullOrEmpty(location))
      {
         if (location.length() > 2 && 
             location.startsWith("/") && location.endsWith("/"))
         {
            pattern = location.substring(1, location.length()-1);
         }
         else
         {
            int line = StringUtil.parseInt(location, 0);
            if (line > 0)
               pos = FilePosition.create(line, 1);
         }
      }
      
      // dispatch
      eventBus_.fireEvent(
        new OpenPresentationSourceFileEvent(fsi, fileType, pos, pattern));
   }
   
   private void helpTopic(String topic)
   {
      String packageName = "base";
      int delimLoc = topic.indexOf("::");
      if (delimLoc != -1)
      {
         packageName = topic.substring(0, delimLoc);
         topic = topic.substring(delimLoc+2);
      }
      
      server_.showHelpTopic(topic, packageName, RCompletionType.FUNCTION);
   }
   
   private void helpDoc(String doc)
   {
      doc = normalizePath(doc);
      String url = "help/presentation/?file=" + URL.encodeQueryString(doc);
      eventBus_.fireEvent(new ShowHelpEvent(url));  
   }
   
   private void saveAllSourceDocs()
   {
      commands_.saveAllSourceDocs().execute();
   }
   
   private void quitSession()
   {
      commands_.forceQuitSession().execute();
   }
   
   private void createProjFromGit(String repoUrl, String projDir, String parentDir, String callerID)
   {
      eventBus_.fireEvent(new NewProjectFromVcsEvent(
            VCSConstants.GIT_ID,
            repoUrl,
            projDir,
            parentDir,
            "" /*username*/,
            new TutorialApiCallContext("createProjFromGit", callerID)));
   }
   
   private void createNewProj(String projDir, String parentDir, String createRepo, String callerID)
   {
      eventBus_.fireEvent(new NewProjectFolderEvent(
            projDir,
            parentDir,
            Boolean.parseBoolean(createRepo.trim()),
            new TutorialApiCallContext("createNewProj", callerID)));
   }
   
   private void openProj(final String projFolder, String callerID)
   {
      appServer_.findProjectInFolder(projFolder, new SimpleRequestCallback<String>() {

         @Override
         public void onResponseReceived(String foundProjFile)
         {
            TutorialApiCallContext callContext = new TutorialApiCallContext("openProj", callerID);
            if (StringUtil.isNullOrEmpty(foundProjFile))
            {
               eventBus_.fireEvent(new ApplicationTutorialEvent(
                     ApplicationTutorialEvent.API_ERROR,
                     "Unable to find .Rproj file in [" + projFolder + "]",
                     callContext));
            }
            else
            {
               eventBus_.fireEvent(new SwitchToProjectEvent(foundProjFile, true, callContext));
            }
         }
      });
   }
   
   private void getState(String callerID)
   {
      gitServer_.gitListRemotes(new ServerRequestCallback<JsArray<RemotesInfo>>()
      {
         @Override
         public void onResponseReceived(JsArray<RemotesInfo> remotes)
         {
            SessionInfo sessionInfo = session_.getSessionInfo();
            eventBus_.fireEvent(new AppStateTutorialEventPro(sessionInfo.getActiveProjectFile(),
                                                             remotes, callerID));
         }

         @Override
         public void onError(ServerError error)
         {
            Debug.logError(error);
            eventBus_.fireEvent(new ApplicationTutorialEvent(
                  ApplicationTutorialEvent.API_ERROR,
                  error.getMessage(),
                  new TutorialApiCallContext("getState", callerID)));
         }
      });
   }

   private String normalizePath(String path)
   {
      return FilePathUtils.normalizePath(
         path, 
         pWorkbenchContext_.get().getCurrentWorkingDir().getPath());
   }
   
   private static class RStudioApiMessage extends JavaScriptObject
   {
      protected RStudioApiMessage() {}
      
      public final native String getMethod() /*-{
         return this.method;
      }-*/;
      public final native JsArrayString getParams() /*-{
         return this.params;
      }-*/;
   }
   
   private final Session session_;
   private final EventBus eventBus_;
   private final Commands commands_;
   private final Provider<WorkbenchContext> pWorkbenchContext_;
   private final Provider<FileTypeRegistry> pFileTypeRegistry_;
   private final WorkbenchServerOperations server_;
   private final ApplicationServerOperations appServer_;
   private final GitServerOperations gitServer_;
}
