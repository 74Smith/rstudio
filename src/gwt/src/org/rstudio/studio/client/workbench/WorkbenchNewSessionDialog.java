/*
 * WorkbenchNewSessionDialog.java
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


// TODO: Go fetch the default version for a given project dir

// TODO: UI for New Session dialog

package org.rstudio.studio.client.workbench;

import org.rstudio.core.client.widget.ModalDialog;
import org.rstudio.core.client.widget.OperationWithInput;
import org.rstudio.studio.client.application.model.RVersionSpec;
import org.rstudio.studio.client.application.model.RVersionsInfo;
import org.rstudio.studio.client.application.ui.RVersionSelectWidget;

import com.google.gwt.core.client.GWT;
import com.google.gwt.resources.client.ClientBundle;
import com.google.gwt.resources.client.CssResource;
import com.google.gwt.user.client.ui.Grid;
import com.google.gwt.user.client.ui.Label;
import com.google.gwt.user.client.ui.Widget;

public class WorkbenchNewSessionDialog extends ModalDialog<WorkbenchNewSessionDialog.Result>
{
   public class Result
   {
      public Result(boolean isProject, String directory, RVersionSpec rVersion)
      {
         isProject_ = isProject;
         directory_ = directory;
         rVersion_ = rVersion;
      }
      
      public boolean isProject() { return isProject_; }
      public String getDirectory() { return directory_; }
      public RVersionSpec getRVersion() { return rVersion_; }
      
      private final boolean isProject_;
      private final String directory_;
      private final RVersionSpec rVersion_;
   }

   
   public WorkbenchNewSessionDialog(
            WorkbenchContext workbenchContext,
            OperationWithInput<Result> operation) 
   {
      super("New R Session", operation);
      workbenchContext_ = workbenchContext;
   }

   @Override
   protected Widget createMainWidget() 
   {
      Styles styles = RESOURCES.styles();
      Grid grid = new Grid(3, 2);
      grid.setStylePrimaryName(styles.mainWidget());
  
      
      rVersionSelector_ = new RVersionSelectWidget(
            "", 
            workbenchContext_.getRVersionsInfo().getAvailableRVersions(),
            false,
            false); 
      grid.setWidget(2, 0, new Label("R version:"));
      grid.setWidget(2, 1, rVersionSelector_);
      
      // decide on default R version
      updateDefaultRVersion();
      
      
      return grid;
   }

   @Override
   protected Result collectInput() 
   {
      return new Result(isProject(), getDirectory(), getRVersion());
   }
   
   private boolean isProject()
   {
      return workbenchContext_.getActiveProjectFile() != null;
   }
   
   private String getDirectory()
   {
      return isProject() ? workbenchContext_.getActiveProjectDir().getPath():
                           workbenchContext_.getCurrentWorkingDir().getPath();
   }
   
   private RVersionSpec getRVersion()
   {
      return rVersionSelector_.getRVersion();
   }
   
   private void updateDefaultRVersion()
   {
      String rVersion, rVersionHome;
      RVersionsInfo rVersions = workbenchContext_.getRVersionsInfo();
      if (isProject() && rVersions.getRestoreProjectRVersion())
      {
         // use current R version
         rVersion = rVersions.getRVersion();
         rVersionHome = rVersions.getRVersionHome();  
      }
      else
      {
         // use default R version
         rVersion = rVersions.getDefaultRVersion();
         rVersionHome = rVersions.getDefaultRVersionHome();
      }
      RVersionSpec version = RVersionSpec.create(rVersion, rVersionHome);
      rVersionSelector_.setRVersion(version);
   }
   
   private final WorkbenchContext workbenchContext_;
   private RVersionSelectWidget rVersionSelector_;

   static interface Styles extends CssResource
   {
      String mainWidget();
   }
  
   interface Resources extends ClientBundle
   {
      @Source("WorkbenchNewSessionDialog.css")
      Styles styles();
   }
   
   static Resources RESOURCES = (Resources)GWT.create(Resources.class) ;
   public static void ensureStylesInjected()
   {
      RESOURCES.styles().ensureInjected();
   }

}
