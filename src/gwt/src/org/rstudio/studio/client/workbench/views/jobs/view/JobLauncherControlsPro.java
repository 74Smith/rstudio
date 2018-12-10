/*
 * JobLauncherControlsPro.java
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
package org.rstudio.studio.client.workbench.views.jobs.view;

import com.google.gwt.core.client.JavaScriptObject;
import com.google.gwt.dom.client.DivElement;
import com.google.gwt.dom.client.Element;
import org.rstudio.core.client.ExternalJavaScriptLoader;
import org.rstudio.core.client.files.FileSystemItem;
import org.rstudio.core.client.widget.DirectoryChooserTextBox;
import org.rstudio.core.client.widget.FileChooserTextBox;

import com.google.gwt.core.client.GWT;
import com.google.gwt.uibinder.client.UiBinder;
import com.google.gwt.uibinder.client.UiField;
import com.google.gwt.user.client.ui.CheckBox;
import com.google.gwt.user.client.ui.Composite;
import com.google.gwt.user.client.ui.ListBox;
import com.google.gwt.user.client.ui.Widget;

public class JobLauncherControlsPro extends Composite
{
   private static JobLauncherControlsProUiBinder uiBinder = GWT
         .create(JobLauncherControlsProUiBinder.class);

   interface JobLauncherControlsProUiBinder extends UiBinder<Widget, JobLauncherControlsPro>
   {
   }

   public JobLauncherControlsPro()
   {
      file_ = new FileChooserTextBox("R Script", null);
      dir_ = new DirectoryChooserTextBox("Working Directory", null);

      initWidget(uiBinder.createAndBindUi(this));
      
      exportEnv_.addItem("(Don't copy)", "");
      exportEnv_.addItem("To global environment", "R_GlobalEnv");
      exportEnv_.addItem("To results object in global environment", "local");

      // load the Javascript for launcher-specific job options UI
      //String launcherUiURL = server_.getApplicationURL("launcher/js/launcher.js");
      launcherUiLoader_.addCallback(() -> {
         createLauncherUI(launcherUIDiv_ /*, input: LaunchInput */);
      });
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

   public boolean importEnv()
   {
      return importEnv_.getValue();
   }

   public String exportEnv()
   {
      String env = exportEnv_.getSelectedValue();
      if (env == "local")
      {
         env = FileSystemItem.createFile(file_.getText()).getStem() + "_results";
      }
      return env;
   }

   public static native JavaScriptObject createLauncherUI(Element container) /*-{
      var launcherUi = $wnd.launcherUi(container, null);
      return launcherUi;
   }-*/;

   private final static ExternalJavaScriptLoader launcherUiLoader_ =
         new ExternalJavaScriptLoader("/launcher/js/launcher.js");

   @UiField(provided=true) FileChooserTextBox file_;
   @UiField(provided=true) DirectoryChooserTextBox dir_;
   @UiField CheckBox importEnv_;
   @UiField ListBox exportEnv_;
   @UiField DivElement launcherUIDiv_;
}
