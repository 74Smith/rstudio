/*
 * JobLauncherEnvironmentControls.java
 *
 * Copyright (C) 2009-20 by RStudio, Inc.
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
package org.rstudio.studio.client.workbench.views.jobs.view;

import com.google.gwt.resources.client.CssResource;
import org.rstudio.core.client.ElementIds;
import org.rstudio.core.client.files.FileSystemItem;
import org.rstudio.core.client.widget.DirectoryChooserTextBox;
import org.rstudio.core.client.widget.FileChooserTextBox;

import com.google.gwt.core.client.GWT;
import com.google.gwt.uibinder.client.UiBinder;
import com.google.gwt.uibinder.client.UiField;
import com.google.gwt.user.client.ui.Composite;
import com.google.gwt.user.client.ui.Widget;
import org.rstudio.studio.client.RStudioGinjector;
import org.rstudio.studio.client.workbench.views.jobs.events.LauncherJobScriptSelectedEvent;

public class JobLauncherEnvironmentControls extends Composite
{
   private static JobLauncherControlsProUiBinder uiBinder = GWT
         .create(JobLauncherControlsProUiBinder.class);

   interface JobLauncherControlsProUiBinder extends UiBinder<Widget, JobLauncherEnvironmentControls>
   {
   }

   public interface Styles extends CssResource
   {
      String spaced();
      String header();
      String outer();
   }
   
   public JobLauncherEnvironmentControls(boolean browseButtonDisabled)
   {
      file_ = new FileChooserTextBox("R Script", null, ElementIds.TextBoxButtonId.PRO_JOB_SCRIPT,
            browseButtonDisabled, null,
            () -> RStudioGinjector.INSTANCE.getEventBus().fireEvent(
                  new LauncherJobScriptSelectedEvent(file_.getText())));
      
      dir_ = new DirectoryChooserTextBox("Working Directory", 
            ElementIds.TextBoxButtonId.PRO_JOB_DIR, browseButtonDisabled, null);

      initWidget(uiBinder.createAndBindUi(this));
   }

   public void setScriptPath(FileSystemItem path)
   {
      file_.setText(path.getPath());
   }

   public void setWorkingDir(FileSystemItem dir)
   {
      dir_.setText(dir.getPath());
   }

   public void hideScript()
   {
      file_.setVisible(false);
   }

   public String scriptPath()
   {
      return file_.getText();
   }

   public String workingDir()
   {
      return dir_.getText();
   }

   @UiField(provided=true) FileChooserTextBox file_;
   @UiField(provided=true) DirectoryChooserTextBox dir_;
}
