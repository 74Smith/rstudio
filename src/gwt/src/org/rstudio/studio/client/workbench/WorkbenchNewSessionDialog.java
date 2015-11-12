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

package org.rstudio.studio.client.workbench;

import org.rstudio.core.client.widget.ModalDialog;
import org.rstudio.core.client.widget.OperationWithInput;
import org.rstudio.studio.client.application.model.RVersionSpec;

import com.google.gwt.core.client.GWT;
import com.google.gwt.resources.client.ClientBundle;
import com.google.gwt.resources.client.CssResource;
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
      Label label = new Label();
      label.addStyleName(RESOURCES.styles().mainWidget());
      return label;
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
      return null;
   }
   
   private final WorkbenchContext workbenchContext_;
   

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
