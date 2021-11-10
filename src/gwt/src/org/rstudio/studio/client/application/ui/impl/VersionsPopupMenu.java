/*
 * VersionsPopupMenu.java
 *
 * Copyright (C) 2021 by RStudio, PBC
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


import org.rstudio.core.client.ClassIds;
import org.rstudio.core.client.ElementIds;
import org.rstudio.core.client.resources.ImageResource2x;
import org.rstudio.core.client.SafeHtmlUtil;
import org.rstudio.core.client.StringUtil;
import org.rstudio.core.client.command.AppCommand;
import org.rstudio.core.client.theme.res.ThemeResources;
import org.rstudio.core.client.widget.ToolbarButton;
import org.rstudio.core.client.widget.ToolbarMenuButton;
import org.rstudio.core.client.widget.ToolbarPopupMenu;
import org.rstudio.studio.client.application.events.EventBus;
import org.rstudio.studio.client.application.events.RVersionsChangedEvent;
import org.rstudio.studio.client.application.events.SwitchToRVersionEvent;
import org.rstudio.studio.client.application.model.RVersionSpec;
import org.rstudio.studio.client.application.model.RVersionsInfo;
import org.rstudio.studio.client.workbench.model.SessionInfo;

import com.google.gwt.core.client.GWT;
import com.google.gwt.core.client.JsArray;
import com.google.gwt.core.client.Scheduler;
import com.google.gwt.resources.client.ClientBundle;
import com.google.gwt.resources.client.CssResource;
import com.google.gwt.resources.client.ImageResource;
import com.google.gwt.safehtml.shared.SafeHtmlBuilder;
import com.google.gwt.user.client.ui.MenuItem;
import com.google.gwt.user.client.ui.Widget;


public class VersionsPopupMenu extends ToolbarPopupMenu
{
   public VersionsPopupMenu(SessionInfo sessionInfo, 
                            Widget separator,
                            EventBus eventBus,
                            String identifier)
   {
      super();
      separator_ = separator;
      eventBus_ = eventBus;
      visible_ = true;
    
      // initialize toolbar button
      toolbarButton_ = new ToolbarMenuButton(
            ToolbarButton.NoText, 
            ToolbarButton.NoTitle, 
            RES.iconEmpty(), 
            this, 
            true);
      toolbarButton_.addStyleName(RES.styles().button());
      ElementIds.assignElementId(toolbarButton_, identifier);

      // update UI
      update(sessionInfo.getRVersionsInfo());
      
      // subscribe to changes
      eventBus_.addHandler(RVersionsChangedEvent.TYPE, 
                           new RVersionsChangedEvent.Handler()
      {
         @Override
         public void onRVersionsChanged(RVersionsChangedEvent event)
         {
            update(event.getRVersionsInfo());
         }
      });
   }
      
   public ToolbarButton getToolbarButton()
   {
      return toolbarButton_;
   }
   
   public void setVisibility(boolean visible)
   {
      visible_ = visible;
      updateButtonVisibility();
   }
   
   private void update(RVersionsInfo versionsInfo)
   { 
      versionsInfo_ = versionsInfo;
      
      updateButtonVisibility();

      clearItems();
      
      if (versionsInfo.isMultiVersion())
      {
         toolbarButton_.setText("R " + versionsInfo.getRVersion());
         
         JsArray<RVersionSpec> rVersions = versionsInfo.getAvailableRVersions();
         
         // check for duplicates (need to disambiguate home paths if there are)
         boolean duplicates = RVersionSpec.hasDuplicates(rVersions);
          
         for (int i = 0; i<rVersions.length(); i++)
         {
            final RVersionSpec version = rVersions.get(i);
            boolean module = !StringUtil.isNullOrEmpty(version.getModule());

            final String versionStyle = RES.styles().version() + " " + ClassIds.getClassId(ClassIds.VERSIONS_POPUP_VALUE);

            // build text
            SafeHtmlBuilder sb = new SafeHtmlBuilder();
            if (module)
               SafeHtmlUtil.appendSpan(sb, 
                                       versionStyle,
                                       "Module " + version.getModule());
            else
               SafeHtmlUtil.appendSpan(sb, 
                                       versionStyle,
                                       "R version " + version.getVersion());
            
            
            if (duplicates)
            {
               SafeHtmlUtil.appendSpan(sb, 
                                       RES.styles().homePath(),
                                       version.getRHome());
            }
            
            if (!version.getLabel().isEmpty())
            {
               SafeHtmlUtil.appendSpan(sb, 
                                       RES.styles().homePath(),
                                       version.getLabel());
            }
            
            ImageResource image = null;
            if (version.getRHome().equals(versionsInfo.getRVersionHome()) &&
                version.getLabel().equals(versionsInfo.getRVersionLabel()))
               image = new ImageResource2x(ThemeResources.INSTANCE.menuCheck2x());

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
            if (image != null)
               ClassIds.assignClassId(menu.getElement(), ClassIds.VERSIONS_POPUP_CHECKED);
            addItem(menu);
                  
         }
      }
   }
      
   
   
   private void updateButtonVisibility()
   {
      separator_.setVisible(visible_ && versionsInfo_.isMultiVersion());
      toolbarButton_.setVisible(visible_ && versionsInfo_.isMultiVersion());
   }
   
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
   
   private RVersionsInfo versionsInfo_;
   private final EventBus eventBus_;
   private Widget separator_;
   private ToolbarMenuButton toolbarButton_;
   private boolean visible_;
 

}
