/*
 * PresentationDispatcherPro.java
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

package org.rstudio.studio.client.workbench.views.presentation;

import org.rstudio.core.client.files.FileSystemItem;
import org.rstudio.studio.client.application.events.EventBus;
import org.rstudio.studio.client.common.GlobalDisplay;
import org.rstudio.studio.client.common.codetools.RCompletionType;
import org.rstudio.studio.client.common.filetypes.FileTypeRegistry;
import org.rstudio.studio.client.common.filetypes.events.OpenPresentationSourceFileEvent;
import org.rstudio.studio.client.server.VoidServerRequestCallback;
import org.rstudio.studio.client.workbench.WorkbenchContext;
import org.rstudio.studio.client.workbench.commands.Commands;
import org.rstudio.studio.client.workbench.model.Session;
import org.rstudio.studio.client.workbench.model.SessionInfo;
import org.rstudio.studio.client.workbench.views.console.events.SendToConsoleEvent;
import org.rstudio.studio.client.workbench.views.help.events.ShowHelpEvent;
import org.rstudio.studio.client.workbench.views.presentation.model.PresentationServerOperations;
import org.rstudio.studio.client.workbench.views.presentation.model.PresentationState;

import com.google.gwt.core.client.GWT;
import com.google.gwt.event.shared.GwtEvent;
import com.google.gwt.http.client.URL;
import com.google.gwt.user.client.Window;
import com.google.inject.Inject;

public class PresentationDispatcherPro extends PresentationDispatcher
{   
   @Inject
   public PresentationDispatcherPro(PresentationServerOperations server,
                                    GlobalDisplay globalDisplay,
                                    EventBus eventBus,
                                    Commands commands,
                                    FileTypeRegistry fileTypeRegistry,
                                    Session session,
                                    WorkbenchContext workbenchContext)
   {
      super(eventBus, fileTypeRegistry);
      server_ = server;
      globalDisplay_ = globalDisplay;
      commands_ = commands;
      session_ = session;
      workbenchContext_ = workbenchContext;
   }
   
   @Override
   protected void performOtherCommand(String cmdName, 
                                      String params, 
                                      String param1, 
                                      String param2)
   {
      if (cmdName.equals("help-doc"))
         performHelpDocCommand(param1, param2);
      else if (cmdName.equals("help-topic"))
         performHelpTopicCommand(param1, param2);
      else if (cmdName.equals("console"))
         performConsoleCommand(params);
      else if (cmdName.equals("console-input"))
         performConsoleInputCommand(params);
      else if (cmdName.equals("execute"))
         performExecuteCommand(params);
      else if (cmdName.equals("pause"))
         performPauseCommand();
      else if (cmdName.equals("tutorial"))
         performTutorialCommand(params);
      else 
      {
         globalDisplay_.showErrorMessage(
                        "Unknown Presentation Command", 
                        cmdName + ": " + params);
      }
   }
   
   @Override
   protected void fireOpenSourceFileEvent(OpenPresentationSourceFileEvent event) 
   {
      fireEventFromTutorialDirectory(event);
   }
   
   
   private void performHelpDocCommand(String param1, String param2)
   {
      if (param1 != null)
      {
         String docFile = getPresentationPath(param1);
         String url = "help/presentation/?file=" + URL.encodeQueryString(docFile);
         eventBus_.fireEvent(new ShowHelpEvent(url));  
      }
   }
   
   private void performHelpTopicCommand(String param1, String param2)
   {
      // split on :: if it's there
      if (param1 != null)
      {
         String topic = param1;
         String packageName = null;
         int delimLoc = param1.indexOf("::");
         if (delimLoc != -1)
         {
            packageName = param1.substring(0, delimLoc);
            topic = param1.substring(delimLoc+2);
         }
         
         server_.showHelpTopic(topic, packageName, RCompletionType.FUNCTION);
      }
   }
      
   private void performConsoleCommand(String params)
   {  
      String[] cmds = params.split(",");
      for (String cmd : cmds)
      {         
         cmd = cmd.trim();
         if (cmd.equals("maximize"))
            commands_.maximizeConsole().execute();
         else if (cmd.equals("clear"))
            commands_.consoleClear().execute();
         else
            globalDisplay_.showErrorMessage("Unknown Console Directive", cmd);
      }
   }
   
   private void performPauseCommand()
   {
      context_.pauseMedia();
   }
   
   private void performTutorialCommand(String params)
   {
      String projectParam = URL.encodeQueryString(params);
      String url = GWT.getHostPageBaseURL() + "?project=" + projectParam;
      Window.Location.assign(url);
   }
   
   private void performConsoleInputCommand(String params)
   {
      fireEventFromTutorialDirectory(new SendToConsoleEvent(params, 
                                                            true, 
                                                            false, 
                                                            true));
   }
   
   private void performExecuteCommand(String params)
   {
      server_.presentationExecuteCode(params, new VoidServerRequestCallback());
   }
   
   private void fireEventFromTutorialDirectory(final GwtEvent<?> event)
   {
      SessionInfo sessionInfo = session_.getSessionInfo();
      PresentationState state = sessionInfo.getPresentationState();
      FileSystemItem projectDir = sessionInfo.getActiveProjectDir();
      if (state.isTutorial() && (projectDir != null))
      {
         if (!workbenchContext_.getCurrentWorkingDir().equalTo(projectDir))
         {
            server_.setWorkingDirectory(projectDir.getPath(),
                                        new VoidServerRequestCallback() {
               @Override
               protected void onSuccess()
               {
                  eventBus_.fireEvent(event);
               }
            });
            
         }
         else
         {
            eventBus_.fireEvent(event);
         }
      }
      else
      {
         eventBus_.fireEvent(event);
      }
   }
    
   private final PresentationServerOperations server_;
   private final GlobalDisplay globalDisplay_;
   private final Commands commands_;
   private final Session session_;
   private final WorkbenchContext workbenchContext_;
}
