/*
 * JobLauncherDialogPro.java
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

import org.rstudio.core.client.StringUtil;
import org.rstudio.core.client.files.FileSystemItem;
import org.rstudio.core.client.widget.ModalDialog;
import org.rstudio.core.client.widget.OperationWithInput;
import org.rstudio.studio.client.launcher.model.ContainerPro;
import org.rstudio.studio.client.launcher.model.LaunchSpecPro;
import org.rstudio.studio.client.launcher.model.LauncherJobPro;

import com.google.gwt.user.client.ui.Widget;

public class JobLauncherDialogPro extends ModalDialog<LauncherJobPro>
{
   public JobLauncherDialogPro(String caption,
                               String jobName,
                               String userName,
                               FileSystemItem scriptPath,
                               OperationWithInput<LauncherJobPro> operation)
   {
      this(caption, jobName, userName, scriptPath, scriptPath.getParentPath(), null, operation);
   }
   
   public JobLauncherDialogPro(String caption,
                               String jobName,
                               String userName,
                               FileSystemItem scriptPath,
                               FileSystemItem workingDir,
                               String code,
                               OperationWithInput<LauncherJobPro> operation)
   {
      super(caption, operation);

      controls_ = new JobLauncherControlsPro();

      if (scriptPath != null)
         controls_.setScriptPath(scriptPath);

      if (workingDir != null)
         controls_.setWorkingDir(workingDir);

      if (code != null)
         controls_.hideScript();
      
      code_ = code;
      jobName_ = jobName;
      user_ = userName;

      setOkButtonCaption("Start");
   }

   @Override
   protected LauncherJobPro collectInput()
   {
      // build up launcher job definition based on UI selections

      // if launcher settings not valid, return null
      LaunchSpecPro launcherSpec = controls_.getLaunchSpec();
      if (launcherSpec == null)
         return null;

      LauncherJobPro jobSpec = new LauncherJobPro();
      jobSpec.cluster = launcherSpec.cluster;
      if (!StringUtil.isNullOrEmpty(launcherSpec.container_image))
      {
         jobSpec.container = new ContainerPro();
         jobSpec.container.image = launcherSpec.container_image;
      }
      jobSpec.placementConstraints = launcherSpec.placement_constraints;
      jobSpec.queues = launcherSpec.queues;
      jobSpec.name = launcherSpec.name;
      jobSpec.resourceLimits = launcherSpec.resource_limits;
      jobSpec.user = user_;

      // TODO (gary) remove this, only a test
      jobSpec.args = new String[] {"--slave", "--no-save", "--no-restore"};
      jobSpec.command = "R";
      jobSpec.stdin = "for (i in 1:120) {cat(i);cat('\n');Sys.sleep(1)}";

      return jobSpec;

      // TODO (gary) populate job settings
//      if (code_ == null)
//      {
//         return JobLaunchSpecPro.createScriptPathSpec(jobName_,
//               controls_.scriptPath(),
//               "unknown", // encoding unknown (will try to look it up later)
//               controls_.workingDir());
//      }
//      else
//      {
//         return JobLaunchSpecPro.createCodeSpec(jobName_,
//               code_,
//               controls_.workingDir());
//      }
   }
   
   @Override
   protected boolean validate(LauncherJobPro launcherJobSpec)
   {
      if (launcherJobSpec == null)
         return false;

      // we need either a path to a script to run or a code snippet
      // TODO (gary)
      return true;
   }

   @Override
   protected Widget createMainWidget()
   {
      return controls_;
   }
   
   private final String code_;
   private final String jobName_;
   private final String user_;
   private JobLauncherControlsPro controls_;
}
