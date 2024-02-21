/*
 * JobLauncherClusterControls.java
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

import com.google.gwt.dom.client.DivElement;
import com.google.gwt.resources.client.CssResource;
import org.rstudio.core.client.StringUtil;
import org.rstudio.core.client.files.FileSystemItem;
import org.rstudio.core.client.theme.res.ThemeStyles;

import com.google.gwt.core.client.GWT;
import com.google.gwt.uibinder.client.UiBinder;
import com.google.gwt.uibinder.client.UiField;
import com.google.gwt.user.client.ui.Composite;
import com.google.gwt.user.client.ui.Widget;
import org.rstudio.studio.client.RStudioGinjector;
import org.rstudio.studio.client.launcher.events.LaunchSpecModifiedEvent;
import org.rstudio.studio.client.launcher.model.LaunchInput;
import org.rstudio.studio.client.launcher.model.LaunchSpec;
import org.rstudio.studio.client.launcher.model.LauncherUiOptions;
import org.rstudio.studio.client.launcher.ui.LauncherUi;
import org.rstudio.studio.client.workbench.views.jobs.events.LauncherJobScriptSelectedEvent;

import jsinterop.base.Js;
import jsinterop.base.JsPropertyMap;

public class JobLauncherClusterControls extends Composite
   implements LauncherJobScriptSelectedEvent.Handler
{
   private static JobLauncherClusterControlsUiBinder uiBinder = GWT
         .create(JobLauncherClusterControlsUiBinder.class);

   interface JobLauncherClusterControlsUiBinder extends UiBinder<Widget, JobLauncherClusterControls>
   {
   }

   public interface Styles extends CssResource
   {
      String spaced();
      String outer();
      String fieldset();
      String inputerror();
      String inputaddon();
      String inputhint();
      String linktweaks();
      String labelwidth();
   }

   public JobLauncherClusterControls(String jobName)
   {
      this(jobName, null, null);
   }

   public JobLauncherClusterControls(String jobName,
                                     String rpcUrlPrefix,
                                     LaunchSpec sessionLaunchSpec)
   {
      initialJobName_ = jobName;

      initWidget(uiBinder.createAndBindUi(this));

      // load the Javascript for launcher-specific job options UI
      LauncherUi.load(() -> {
         LaunchInput input = new LaunchInput();
         input.default_names = new String[]{initialJobName_};
         input.launch_spec = null;
         input.show_clusters = "non-interactive";
         input.workbenches = new String[]{"RStudio"};

         // If the current session is running in a container, use that container
         // by default for downstream jobs.
         if (sessionLaunchSpec != null &&
             !StringUtil.isNullOrEmpty(sessionLaunchSpec.container_image))
         {
            input.last_used_container_images =
               Js.cast(JsPropertyMap.of(sessionLaunchSpec.cluster,
                                        sessionLaunchSpec.container_image));
         }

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

         launcherUi_ = LauncherUi.launcherUi(launcherUiDiv_, rpcUrlPrefix, input, options);
         setOnLaunchSpecModified(launcherUi_);
      }, rpcUrlPrefix);
      RStudioGinjector.INSTANCE.getEventBus().addHandler(LauncherJobScriptSelectedEvent.TYPE, this);
   }

   // add an event trigger to the launcher ui so GWT can listen for changes
   private native void setOnLaunchSpecModified(LauncherUi ui) /*-{
      var self = this; 
      var callback = $entry(function(spec) {
         self.@org.rstudio.studio.client.workbench.views.jobs.view.JobLauncherClusterControls::onLaunchSpecModified(*)(spec);
      });
      ui.setOnLaunchSpecModified(callback);
   }-*/;

   private void onLaunchSpecModified(LaunchSpec spec) {
      RStudioGinjector.INSTANCE.getEventBus().fireEvent(new LaunchSpecModifiedEvent(spec));
   }

   public LaunchSpec getLaunchSpec()
   {
      if (launcherUi_ == null)
         return null;

      return launcherUi_.getLaunchSpec();
   }
   
   @Override
   public void onLauncherJobScriptSelected(LauncherJobScriptSelectedEvent event)
   {
      // if user hasn't edited job name, then update it to match selected script
      if (launcherUi_ != null)
      {
         if (StringUtil.equals(launcherUi_.getJobName(), initialJobName_))
         {
            String newName = FileSystemItem.getNameFromPath(event.getScriptPath());
            launcherUi_.setJobName(newName);
            initialJobName_ = newName;
         }
      }
   }
   
   private LauncherUi launcherUi_;
   private String initialJobName_;

   @UiField DivElement launcherUiDiv_;
   @UiField Styles styles_;
}
