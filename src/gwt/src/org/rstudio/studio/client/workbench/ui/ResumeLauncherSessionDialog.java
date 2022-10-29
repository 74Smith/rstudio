/*
 * ResumeLauncherSessionDialog.java
 *
 * Copyright (C) 2022 by RStudio, PBC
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
package org.rstudio.studio.client.workbench.ui;

import com.google.gwt.aria.client.Roles;
import com.google.gwt.core.client.GWT;
import com.google.gwt.dom.client.DivElement;
import com.google.gwt.resources.client.CssResource;
import com.google.gwt.uibinder.client.UiBinder;
import com.google.gwt.uibinder.client.UiField;
import com.google.gwt.user.client.ui.Widget;
import org.rstudio.core.client.theme.res.ThemeStyles;
import org.rstudio.core.client.widget.ModalDialog;
import org.rstudio.core.client.widget.OperationWithInput;
import org.rstudio.studio.client.RStudioGinjector;
import org.rstudio.studio.client.launcher.model.LaunchInput;
import org.rstudio.studio.client.launcher.model.LaunchSpec;
import org.rstudio.studio.client.launcher.model.LauncherUiOptions;
import org.rstudio.studio.client.launcher.ui.LauncherUi;

public class ResumeLauncherSessionDialog extends ModalDialog<ResumeLauncherSessionDialog.Result>
{
   interface JobLauncherSessionDialogUiBinder extends UiBinder<Widget, ResumeLauncherSessionDialog>
   {
   }
   
   private static JobLauncherSessionDialogUiBinder uiBinder = GWT
         .create(JobLauncherSessionDialogUiBinder.class);
   
   public static class Result
   {
      public Result(LaunchSpec launchSpec)
      {
         launchSpec_ = launchSpec;
      }
   
      public LaunchSpec getLaunchSpec() { return launchSpec_; }
      
      private final LaunchSpec launchSpec_;
   }
   
   /**
    * Construct with a default job name but no launcher parameters.
    */
   public ResumeLauncherSessionDialog(String caption,
                                      String okButtonCaption,
                                      String jobName,
                                      OperationWithInput<ResumeLauncherSessionDialog.Result> operation)
   {
      super(caption, Roles.getDialogRole(), operation);
      sharedInit(okButtonCaption, jobName, null);
   }
   
   /**
    * Construct with launcher parameters
    */
   public ResumeLauncherSessionDialog(String caption,
                                      String okButtonCaption,
                                      LaunchSpec launchSpec,
                                      OperationWithInput<ResumeLauncherSessionDialog.Result> operation)
   {
      super(caption, Roles.getDialogRole(), operation);

      sharedInit(okButtonCaption, launchSpec.name, launchSpec);
   }
   
   private void sharedInit(String okButtonCaption,
                           String jobName,
                           LaunchSpec launchSpec)
   {
      setOkButtonCaption(okButtonCaption);
      
      mainWidget_ = uiBinder.createAndBindUi(this);
      
      // load the Javascript for launcher-specific job options UI
      LauncherUi.load(() -> {
         LaunchInput input = new LaunchInput();
         input.default_names = new String[]{jobName};
         input.launch_spec = launchSpec;
         input.show_clusters = "interactive";
         input.workbenches = new String[]{"RStudio"};

         // override UI styles to match Gwt (versus default bootstrap)
         LauncherUiOptions options = new LauncherUiOptions();
         options.fieldset_class = styles_.fieldset();
         options.form_group_class = styles_.spaced();
         options.input_addon_class = styles_.inputaddon();
         options.input_hint_class = styles_.inputhint();
         options.input_hint_error_class = styles_.inputhint() + " " + styles_.inputerror();
         options.job_name_label = "Session Name";
         options.job_name_placeholder = jobName;
         options.label_class = "gwt-Label" + " " + styles_.labelwidth();
         options.link_label_class = "rstudio-HyperlinkLabel" + " " +
            ThemeStyles.INSTANCE.handCursor() + " " + styles_.linktweaks();
         options.select_class = "gwt-ListBox";
         options.show_legend = false;
         options.table_layout = true;
         options.textbox_class = "gwt-TextBox";
         options.textbox_error_class = "gwt-TextBox " + styles_.inputerror();
   
         launcherUi_ = LauncherUi.launcherUi(launcherUiDiv_, "../..", input, options);
      });
    }
  
   @Override
   protected Result collectInput()
   {
      return new Result(getLaunchSpec());
   }
   
   @Override
   protected boolean validate(Result input)
   {
      if (input != null)
         return true;
      
      RStudioGinjector.INSTANCE.getGlobalDisplay().showErrorMessage(
            "Workbench Job Options Incomplete",
            "You must specify Workbench Job options to resume the session.");
      return false;
   }
   
   @Override
   protected Widget createMainWidget()
   {
      return mainWidget_;
   }
   
   private LaunchSpec getLaunchSpec()
   {
      if (launcherUi_ == null)
      {
         // not using launcher or launcher UI hasn't completed loading
         return null;
      }
      
      return launcherUi_.getLaunchSpec();
   }
   
   interface Styles extends CssResource
   {
      String fieldset();
      String outer();
      String spaced();
      String inputaddon();
      String inputhint();
      String linktweaks();
      String labelwidth();
      String inputerror();
   }
  
   private LauncherUi launcherUi_;
   private Widget mainWidget_;
   
   @UiField DivElement launcherUiDiv_;
   @UiField Styles styles_;
}
