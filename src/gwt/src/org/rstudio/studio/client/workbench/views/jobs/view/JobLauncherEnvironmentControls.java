/*
 * JobLauncherEnvironmentControls.java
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
package org.rstudio.studio.client.workbench.views.jobs.view;

import com.google.gwt.resources.client.CssResource;
import org.rstudio.core.client.ElementIds;
import org.rstudio.core.client.files.FileSystemItem;
import org.rstudio.core.client.widget.DirectoryChooserTextBox;
import org.rstudio.core.client.widget.FileChooserTextBox;
import org.rstudio.core.client.widget.FormCheckBox;
import org.rstudio.core.client.widget.TextBoxWithButton;

import com.google.gwt.core.client.GWT;
import com.google.gwt.dom.client.Style.Unit;
import com.google.gwt.event.dom.client.ChangeEvent;
import com.google.gwt.event.dom.client.ChangeHandler;
import com.google.gwt.uibinder.client.UiBinder;
import com.google.gwt.uibinder.client.UiField;
import com.google.gwt.user.client.ui.CheckBox;
import com.google.gwt.user.client.ui.Composite;
import com.google.gwt.user.client.ui.Label;
import com.google.gwt.user.client.ui.VerticalPanel;
import com.google.gwt.user.client.ui.Widget;
import org.rstudio.studio.client.RStudioGinjector;
import org.rstudio.studio.client.application.model.RVersionSpec;
import org.rstudio.studio.client.application.model.RVersionsInfo;
import org.rstudio.studio.client.application.ui.RVersionSelectWidget;
import org.rstudio.studio.client.launcher.model.AdaptObject;
import org.rstudio.studio.client.launcher.model.LaunchSpec;
import org.rstudio.studio.client.workbench.model.SessionInfo;
import org.rstudio.studio.client.workbench.views.jobs.events.LauncherJobScriptSelectedEvent;
import org.rstudio.studio.client.launcher.events.LaunchSpecModifiedEvent;

public class JobLauncherEnvironmentControls extends Composite 
   implements LaunchSpecModifiedEvent.Handler
{

   @Override
   public void onLaunchSpecModified(LaunchSpecModifiedEvent event) {
      this.setLaunchSpec(event.getLaunchSpec());
   }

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
   
   public JobLauncherEnvironmentControls(boolean browseButtonDisabled, RVersionsInfo rVersionsInfo)
   {
      file_ = new FileChooserTextBox("R Script", null, ElementIds.TextBoxButtonId.PRO_JOB_SCRIPT,
            browseButtonDisabled, null,
            () -> RStudioGinjector.INSTANCE.getEventBus().fireEvent(
                  new LauncherJobScriptSelectedEvent(file_.getText())));
      
      dir_ = new DirectoryChooserTextBox("Working Directory", 
            ElementIds.TextBoxButtonId.PRO_JOB_DIR, browseButtonDisabled, null);

      if (rVersionsInfo.isMultiVersion())
      {
         rVersion_ = new RVersionSelectWidget("R Version:",
               ElementIds.SelectWidgetId.R_VER_JOB_LAUNCH,
               rVersionsInfo.getAvailableRVersions(),
               true, true, false, false,
               rVersionsInfo.getRVersionSpec());
         
         rVersion_.getElement().getStyle().setPaddingTop(6, Unit.PX);
         rVersion_.getLabel().getElement().getStyle().setMarginRight(6, Unit.PX);

         rVersion_.addChangeHandler(new ChangeHandler()
         {
            @Override
            public void onChange(ChangeEvent event) 
            {
               rHome_.setVisible(rVersion_.isUserSpecified());
            } 
         });
      }

      rHome_ = new TextBoxWithButton("Path to R_HOME", "", "Clear", null,
            ElementIds.TextBoxButtonId.PRO_R_HOME, false, 
            (ClickEvent) -> {
               rHome_.setText("");
      });

      SessionInfo sessionInfo = RStudioGinjector.INSTANCE.getSession().getSessionInfo();
      String rString = sessionInfo.getRVersionsInfo().getRVersion();
      rString = "/opt/R/" + rString;
      rHome_.setPlaceholder("e.g. " + rString);
      rHome_.setVisible(false);

      initWidget(uiBinder.createAndBindUi(this));
      RStudioGinjector.INSTANCE.getEventBus().addHandler(LaunchSpecModifiedEvent.TYPE, this);

      // Don't show the Credentials section unless the job supervisor is enabled.
      if (!sessionInfo.getJobSupervisorEnabled())
      {
         credentialsHeader_.setVisible(false);
         shareCredentials_.setValue(false);
         shareCredentials_.setVisible(false);
      }
      else if (sessionInfo.getAwsRoleArn().isEmpty() &&
               sessionInfo.getDatabricksInstance().isEmpty() &&
               sessionInfo.getSnowflakeRole().isEmpty())
      {
         // Disable the checkbox if there are no credentials to share.
         shareCredentials_.setValue(false);
         shareCredentials_.setEnabled(false);
      }
      else
      {
         shareCredentials_.setValue(true);
      }
      
      // Show auditing UI only if enabled
      auditPanel_.setVisible(sessionInfo.getAuditedJobsEnabled());
      includeAuditDetails_.setValue(sessionInfo.getAuditedJobsEnabled());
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
   
   public boolean includeAuditDetails()
   {
      return includeAuditDetails_.getValue();
   }

   public RVersionSpec getRVersion()
   {
      if (!rVersion_.isUserSpecified())
         return rVersion_.getRVersion();
      else
         return RVersionSpec.create(
               rVersion_.getValue(),
               rHome_.getText(),
               rVersion_.getValue()
            );
   }

   private void updateControlVisibility() 
   {
      if (cachedLaunchSpec_ == null)
         return;

      boolean visible = false;
      String message = "";	
      LaunchSpec sessionLaunchSpec = null;
      try
      {
         sessionLaunchSpec = AdaptObject.asLaunchSpec(
               RStudioGinjector.INSTANCE.getSession().getSessionInfo().getLaunchParameters()
               );
      }
      catch (Error err)
      {
         /* do nothing */
      }
      if (sessionLaunchSpec == null) 
      {
         visible = true;
         message = "The R Versions presented are from the current environment." +
            " Please make sure that the R version you choose exists in the target environment.";
      }
      else if (cachedLaunchSpec_.container_image.toLowerCase() != 
          sessionLaunchSpec.container_image.toLowerCase()) 
      {
         visible = true;
         message = "The R Versions presented are from the current environment." +
            " Please make sure that the R version you choose exists in the target environment.";
      }
      rVersionWarning_.setVisible(visible);
      rVersionWarning_.setText(message);
      rVersion_.setIncludeUserSpecified(visible);
      rHome_.setVisible(false);
   }

   public void setLaunchSpec(LaunchSpec launchSpec) 
   {
      if (launchSpec == null)
         return;

      cachedLaunchSpec_ = launchSpec;
      updateControlVisibility();
   }

   private LaunchSpec cachedLaunchSpec_;

   public boolean shareCredentials()
   {
      return shareCredentials_.getValue();
   }
 
   @UiField Label rVersionWarning_;
   @UiField Label credentialsHeader_;
   @UiField FormCheckBox shareCredentials_;
   @UiField VerticalPanel auditPanel_;
   @UiField FormCheckBox includeAuditDetails_;
   
   @UiField(provided=true) FileChooserTextBox file_;
   @UiField(provided=true) DirectoryChooserTextBox dir_;
   @UiField(provided=true) RVersionSelectWidget rVersion_;
   @UiField(provided=true) TextBoxWithButton rHome_;
}
