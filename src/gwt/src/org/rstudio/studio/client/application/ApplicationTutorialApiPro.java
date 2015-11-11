/*
 * ApplicationTutorialApiPro.java
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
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

import org.rstudio.core.client.Debug;
import org.rstudio.core.client.dom.PostMessageEvent;
import org.rstudio.studio.client.application.events.EventBus;
import org.rstudio.studio.client.common.codetools.RCompletionType;
import org.rstudio.studio.client.server.VoidServerRequestCallback;
import org.rstudio.studio.client.workbench.commands.Commands;
import org.rstudio.studio.client.workbench.events.SessionInitEvent;
import org.rstudio.studio.client.workbench.events.SessionInitHandler;
import org.rstudio.studio.client.workbench.model.Session;
import org.rstudio.studio.client.workbench.model.SessionInfo;
import org.rstudio.studio.client.workbench.model.WorkbenchServerOperations;
import org.rstudio.studio.client.workbench.views.console.events.SendToConsoleEvent;
import org.rstudio.studio.client.workbench.views.help.events.ShowHelpEvent;

import com.google.gwt.core.client.JavaScriptObject;
import com.google.gwt.core.client.JsArrayString;
import com.google.gwt.http.client.URL;
import com.google.inject.Inject;
import com.google.inject.Singleton;

@Singleton
public class ApplicationTutorialApiPro extends ApplicationTutorialApi
{
   @Inject
   ApplicationTutorialApiPro(final Session session,
                             EventBus eventBus, 
                             Commands commands,
                             WorkbenchServerOperations server)
   {
      eventBus_ = eventBus;
      commands_ = commands;
      server_ = server;
      
      eventBus_.addHandler(SessionInitEvent.TYPE, new SessionInitHandler(){
         @Override
         public void onSessionInit(SessionInitEvent sie)
         {
            try
            {
               // check for tutorial api
               SessionInfo sessionInfo = session.getSessionInfo();
               if (sessionInfo.getTutorialApiAvailable())
               {
                  // if we have an origin defined then use postMessage API
                  String clientOrigin = sessionInfo.getTutorialApiClientOrigin();
                  if (clientOrigin != null)
                     exportPostMessageApi(clientOrigin);
                  else 
                     exportJsApi(); 
               }
            }
            catch(Exception ex)
            {
               Debug.logException(ex);
            }
         }
         
      });
   }
   
   private final native void exportJsApi() /*-{
      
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
            helpTopic: $entry(function(topic) {
               thiz.@org.rstudio.studio.client.application.ApplicationTutorialApiPro::helpTopic(Ljava/lang/String;)(topic);
            }),
            helpDoc: $entry(function(doc) {
               thiz.@org.rstudio.studio.client.application.ApplicationTutorialApiPro::helpDoc(Ljava/lang/String;)(doc);
            })
         };
      
      })();  
     
   }-*/;
   
   private final native void exportPostMessageApi(String clientOrigin) /*-{
   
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
      else if (message.getMethod().equals("helpTopic"))
         helpTopic(params.get(0));
      else if (message.getMethod().equals("helpDoc"))
         helpDoc(params.get(0));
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
      String url = "help/presentation/?file=" + URL.encodeQueryString(doc);
      eventBus_.fireEvent(new ShowHelpEvent(url));  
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
   
   private final EventBus eventBus_;
   private final Commands commands_;
   private final WorkbenchServerOperations server_;
   
}
