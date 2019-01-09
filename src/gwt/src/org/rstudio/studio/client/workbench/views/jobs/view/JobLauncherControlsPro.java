/*
 * JobLauncherControlsPro.java
 *
 * Copyright (C) 2009-19 by RStudio, Inc.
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

import com.google.gwt.dom.client.DivElement;
import com.google.gwt.resources.client.CssResource;
import org.rstudio.core.client.StringUtil;
import org.rstudio.core.client.files.FileSystemItem;
import org.rstudio.core.client.theme.res.ThemeStyles;
import org.rstudio.core.client.widget.DirectoryChooserTextBox;
import org.rstudio.core.client.widget.FileChooserTextBox;

import com.google.gwt.core.client.GWT;
import com.google.gwt.uibinder.client.UiBinder;
import com.google.gwt.uibinder.client.UiField;
import com.google.gwt.user.client.ui.Composite;
import com.google.gwt.user.client.ui.Widget;
import org.rstudio.studio.client.launcher.model.LaunchInput;
import org.rstudio.studio.client.launcher.model.LaunchSpec;
import org.rstudio.studio.client.launcher.model.LauncherUiOptions;
import org.rstudio.studio.client.launcher.ui.LauncherUi;

public class JobLauncherControlsPro extends Composite
{
   private static JobLauncherControlsProUiBinder uiBinder = GWT
         .create(JobLauncherControlsProUiBinder.class);

   interface JobLauncherControlsProUiBinder extends UiBinder<Widget, JobLauncherControlsPro>
   {
   }

   public interface Styles extends CssResource
   {
      String spaced();
      String header();
      String outer();
      String check();
      String fieldset();
      String inputerror();
      String inputaddon();
      String inputhint();
      String linktweaks();
      String labelwidth();
   }
   
   public JobLauncherControlsPro(String jobName)
   {
      initialJobName_ = jobName;

      file_ = new FileChooserTextBox("R Script", null, null, () -> {
         // if user hasn't edited job name, then update it to match selected script
         if (launcherUi_ != null)
         {
            if (StringUtil.equals(launcherUi_.getJobName(), initialJobName_))
            {
               String newName = FileSystemItem.getNameFromPath(file_.getText());
               launcherUi_.setJobName(newName);
               initialJobName_ = newName;
            }
         }
      });

      dir_ = new DirectoryChooserTextBox("Working Directory", null);

      initWidget(uiBinder.createAndBindUi(this));

      // load the Javascript for launcher-specific job options UI
      LauncherUi.load(() -> {
         LaunchInput input = new LaunchInput();
         input.default_name = initialJobName_;
         input.launch_spec = null;
         input.show_clusters = "non-interactive";

         // override UI styles to match Gwt (versus default bootstrap)
         LauncherUiOptions options = new LauncherUiOptions();
         options.fieldset_class = styles_.fieldset();
         options.form_group_class = styles_.spaced();
         options.input_addon_class = styles_.inputaddon();
         options.input_hint_class = styles_.inputhint();
         options.input_hint_error_class = styles_.inputhint() + " " + styles_.inputerror();
         options.job_name_label = "Job Name";
         options.job_name_placeholder = "New Job";
         options.label_class = "gwt-Label" + " " + styles_.labelwidth();
         options.link_label_class = "rstudio-HyperlinkLabel" + " " +
            ThemeStyles.INSTANCE.handCursor() + " " + styles_.linktweaks();
         options.select_class = "gwt-ListBox";
         options.show_legend = false;
         options.table_layout = true;
         options.textbox_class = "gwt-TextBox";
         options.textbox_error_class = "gwt-TextBox " + styles_.inputerror();
   
         launcherUi_ = LauncherUi.launcherUi(launcherUiDiv_, "", input, options);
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

   public LaunchSpec getLaunchSpec()
   {
      if (launcherUi_ == null)
         return null;

      return launcherUi_.getLaunchSpec();
   }

   private LauncherUi launcherUi_;
   private String initialJobName_;

   @UiField(provided=true) FileChooserTextBox file_;
   @UiField(provided=true) DirectoryChooserTextBox dir_;
   @UiField DivElement launcherUiDiv_;
   @UiField Styles styles_;
}
