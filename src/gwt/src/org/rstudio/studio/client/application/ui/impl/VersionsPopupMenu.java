/*
 * VersionsPopupMenu.java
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
package org.rstudio.studio.client.application.ui.impl;


import org.rstudio.core.client.SafeHtmlUtil;
import org.rstudio.core.client.command.AppCommand;
import org.rstudio.core.client.theme.res.ThemeResources;
import org.rstudio.core.client.widget.ToolbarButton;
import org.rstudio.core.client.widget.ToolbarPopupMenu;
import org.rstudio.studio.client.application.events.EventBus;
import org.rstudio.studio.client.application.events.SwitchToRVersionEvent;
import org.rstudio.studio.client.application.model.RVersionSpec;
import org.rstudio.studio.client.workbench.model.SessionInfo;

import com.google.gwt.core.client.GWT;
import com.google.gwt.core.client.JsArray;
import com.google.gwt.core.client.Scheduler;
import com.google.gwt.resources.client.ClientBundle;
import com.google.gwt.resources.client.CssResource;
import com.google.gwt.resources.client.ImageResource;
import com.google.gwt.safehtml.shared.SafeHtmlBuilder;
import com.google.gwt.user.client.ui.MenuItem;



public class VersionsPopupMenu extends ToolbarPopupMenu
{
   public VersionsPopupMenu(SessionInfo sessionInfo, 
                            EventBus eventBus)
   {
      super();
      sessionInfo_ = sessionInfo;
      eventBus_ = eventBus;
    
      if (sessionInfo_.getMultiVersion())
      {
         JsArray<RVersionSpec> rVersions = sessionInfo.getAvailableRVersions();
         
         // check for duplicates (need to disambiguate home paths if there are)
         boolean duplicates = hasDuplicates(rVersions);
          
         for (int i = 0; i<rVersions.length(); i++)
         {
            final RVersionSpec version = rVersions.get(i);
            
            // build text
            SafeHtmlBuilder sb = new SafeHtmlBuilder();
            SafeHtmlUtil.appendSpan(sb, 
                                    RES.styles().version(),
                                    "R version " + version.getVersion());
            if (duplicates)
            {
               SafeHtmlUtil.appendSpan(sb, 
                                       RES.styles().homePath(),
                                       version.getRHome());
            }
            
            ImageResource image = null;
            if (version.getRHome().equals(sessionInfo.getRHomeDir()))
               image = ThemeResources.INSTANCE.menuCheck();
            
            String html = AppCommand.formatMenuLabel(
                  image, sb.toSafeHtml().asString(), true, null);
            
            
            
            MenuItem menu = new MenuItem(html, true,
                    new Scheduler.ScheduledCommand()
               {
                  @Override
                  public void execute()
                  {
                     eventBus_.fireEvent(new SwitchToRVersionEvent(version));
                  }
               });
               
            menu.setTitle(version.getRHome());
            addItem(menu);
                  
         }
      }
   }
      
   
   boolean getHasVersions()
   {
      return getItemCount() > 0;
   }
   
   ToolbarButton createToolbarButton()
   {
      ToolbarButton button = new ToolbarButton(
                     "v" + sessionInfo_.getRVersion(),
                     RES.iconEmpty(),
                     this,
                     true);
      button.addStyleName(RES.styles().button());
      return button;
   }
   
   private static boolean hasDuplicates(JsArray<RVersionSpec> rVersions)
   {
      for (int i = 0; i<rVersions.length(); i++)
      {
         for (int j = 0; j<rVersions.length(); j++)
         {
            if (i != j && rVersions.get(i).getVersion().equals(
                          rVersions.get(j).getVersion())) 
               return true;
         }
      }
      
      return false;
   }

   private SessionInfo sessionInfo_;
   private EventBus eventBus_;
   
   interface Resources extends ClientBundle
   {
      @Source("VersionsPopupMenu.css")
      Styles styles();
      
      ImageResource iconEmpty();
   }
   
   interface Styles extends CssResource
   {
      String button();
      String version();
      String homePath();
   }

   private static final Resources RES =  
         (Resources) GWT.create(Resources.class);


   static 
   {
      RES.styles().ensureInjected();
   }

}
