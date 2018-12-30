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

      controls_ = new JobLauncherControlsPro(jobName);

      if (scriptPath != null)
         controls_.setScriptPath(scriptPath);

      if (workingDir != null)
         controls_.setWorkingDir(workingDir);

      if (code != null)
         controls_.hideScript();
      
      code_ = code;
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
      jobSpec.exe = "/bin/bash";
      
      String rCommand;
      if (StringUtil.isNullOrEmpty(controls_.workingDir()))
         rCommand = "";
      else
         rCommand = "cd " + controls_.workingDir() + " && ";

      rCommand += "R --slave --no-save --no-restore";

      if (code_ == null)
      {
         String scriptPath = encodeScriptPath(controls_.scriptPath());
         if (!scriptPath.isEmpty())
         {
            jobSpec.tags = new String[] {"rstudio-r-script-job:" + controls_.scriptPath()};
            rCommand += " -f " + scriptPath;
         }
         else
         {
            // use this to signal "no script selected"
            rCommand = "";
         }
      }
      else
      {
         jobSpec.tags = new String[] {"rstudio-r-code-job"};
         jobSpec.stdin = code_;
      }
      if (!StringUtil.isNullOrEmpty(rCommand))
         jobSpec.args = new String[] {"-c", rCommand};
      else
         jobSpec.args = new String[]{};
      
      return jobSpec;
   }
   
   @Override
   protected boolean validate(LauncherJobPro launcherJobSpec)
   {
      if (launcherJobSpec == null)
         return false;
      
      if (StringUtil.isNullOrEmpty(launcherJobSpec.name))
         launcherJobSpec.name = "Unnamed Launcher Job";

      // we need either a path to a script to run or a code snippet
      return !(launcherJobSpec.args.length == 0) ||
             !StringUtil.isNullOrEmpty(launcherJobSpec.stdin);
   }

   @Override
   protected Widget createMainWidget()
   {
      return controls_;
   }
  
   private String encodeScriptPath(String path)
   {
      if (StringUtil.isNullOrEmpty(path))
      {
         return "";
      }
   
      // if script path begins with "~/", pass it literally so bash can process
      // it when invoked by the launcher.
      //
      // Encode every character after that with backslash to support spaces
      // and any other bash reserved characters.
      //
      // This would not work with a path beginning with "~username/..." form, but
      // that should not be an issue with scripts passed to ad-hoc launcher jobs.
      int startAt = path.startsWith("~/") ? 2 : 0;
      int len = path.length();
      
      StringBuilder result = new StringBuilder((len - startAt) * 2 + startAt);
      if (startAt == 2)
      {
         result.append("~/");
      }
      for (int i = startAt; i < len; i++)
      {
         result.append("\\");
         result.append(path.charAt(i));
      }
      return result.toString();
   }
   
   private final String code_;
   private final String user_;
   private JobLauncherControlsPro controls_;
}
