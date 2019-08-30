/*
 * JobLauncherDialogPro.java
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

import com.google.gwt.aria.client.Roles;
import com.google.gwt.core.client.JsArray;
import org.rstudio.core.client.Debug;
import org.rstudio.core.client.SessionServer;
import org.rstudio.core.client.SessionServerPathMapping;
import org.rstudio.core.client.StringUtil;
import org.rstudio.core.client.files.FileSystemItem;
import org.rstudio.core.client.theme.DialogTabLayoutPanel;
import org.rstudio.core.client.widget.ModalDialog;
import org.rstudio.core.client.widget.OperationWithInput;
import org.rstudio.studio.client.application.Desktop;
import org.rstudio.studio.client.launcher.model.Container;
import org.rstudio.studio.client.launcher.model.LaunchSpec;
import org.rstudio.studio.client.launcher.model.LauncherJob;

import com.google.gwt.user.client.ui.Widget;

import java.util.ArrayList;
import java.util.Comparator;

public class JobLauncherDialogPro extends ModalDialog<LauncherJob>
{
   public JobLauncherDialogPro(String caption,
                               JobLauncherDialog.JobSource source,
                               String userName,
                               FileSystemItem scriptPath,
                               OperationWithInput<LauncherJob> operation)
   {
      this(caption, source, userName, scriptPath, scriptPath.getParentPath(), null, operation, "../..", null);
   }

   public JobLauncherDialogPro(String caption,
                               JobLauncherDialog.JobSource source,
                               String userName,
                               FileSystemItem scriptPath,
                               OperationWithInput<LauncherJob> operation,
                               String rpcUrlPrefix,
                               SessionServer server)
   {
      this(caption, source, userName, scriptPath, scriptPath.getParentPath(), null, operation, rpcUrlPrefix, server);
   }

   public JobLauncherDialogPro(String caption,
                               JobLauncherDialog.JobSource source,
                               String userName,
                               FileSystemItem scriptPath,
                               FileSystemItem workingDir,
                               String code,
                               OperationWithInput<LauncherJob> operation)
   {
      this(caption, source, userName, scriptPath, workingDir, code, operation, "../..", null);
   }

   public JobLauncherDialogPro(String caption,
                               JobLauncherDialog.JobSource source,
                               String userName,
                               FileSystemItem scriptPath,
                               FileSystemItem workingDir,
                               String code,
                               OperationWithInput<LauncherJob> operation,
                               String rpcUrlPrefix,
                               SessionServer server)
   {
      super(caption, Roles.getDialogRole(), operation);
      sessionServer_ = server;

      // for locally launched sessions, we need to determine if we should perform
      // path translation (mapping) when launching jobs - if not, then we need to
      // prevent the user from browsing a directory, as they need to manually enter
      // a script path
      boolean browseButtonDisabled = sessionServer_ != null &&
            !Desktop.isRemoteDesktop() &&
            !sessionServer_.getAllowPathMapping();

      String jobName;
      if (source == JobLauncherDialog.JobSource.Script)
      {
         jobName = scriptPath.getName();
      }
      else
      {
         jobName = JobLauncherDialog.computeSelectionJobName(scriptPath.getPath());
      }
      envControls_ = new JobLauncherEnvironmentControls(browseButtonDisabled);
      clusterControls_ = new JobLauncherClusterControls(jobName, rpcUrlPrefix);

      if (scriptPath != null)
         envControls_.setScriptPath(scriptPath);

      if (workingDir != null)
         envControls_.setWorkingDir(workingDir);

      if (code != null)
         envControls_.hideScript();
      
      code_ = code;
      user_ = userName;

      setOkButtonCaption("Start");
   }

   @Override
   protected LauncherJob collectInput()
   {
      // build up launcher job definition based on UI selections
      boolean transformPaths = !Desktop.isRemoteDesktop() &&
            sessionServer_.getAllowPathMapping() &&
            sessionServer_.getPathMappings().length() > 0;

      // if launcher settings not valid, return null
      LaunchSpec launcherSpec = clusterControls_.getLaunchSpec();
      if (launcherSpec == null)
         return null;

      LauncherJob jobSpec = new LauncherJob();
      jobSpec.cluster = launcherSpec.cluster;
      if (!StringUtil.isNullOrEmpty(launcherSpec.container_image))
      {
         jobSpec.container = new Container();
         jobSpec.container.image = launcherSpec.container_image;
      }
      jobSpec.placementConstraints = launcherSpec.placement_constraints;
      jobSpec.queues = launcherSpec.queues;
      jobSpec.name = launcherSpec.name;
      jobSpec.resourceLimits = launcherSpec.resource_limits;
      jobSpec.user = user_;
      jobSpec.exe = "/bin/bash";
      
      String rCommand;
      String workingDir = envControls_.workingDir();

      if (StringUtil.isNullOrEmpty(workingDir))
      {
         rCommand = "";
      }
      else
      {
         if (transformPaths)
         {
            workingDir = transformPath(workingDir, sessionServer_.getPathMappings());
         }
         rCommand = "cd " + workingDir + " && ";
      }

      rCommand += "R --slave --no-save --no-restore";

      if (code_ == null)
      {
         String scriptPath = StringUtil.escapeBashPath(envControls_.scriptPath(),
                                                       false /*encodeLeadingTilde*/);
         if (!scriptPath.isEmpty())
         {
            if (transformPaths)
            {
               scriptPath = transformPath(scriptPath, sessionServer_.getPathMappings());
            }

            jobSpec.tags = new String[] {"rstudio-r-script-job:" + scriptPath};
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
   protected boolean validate(LauncherJob launcherJobSpec)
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
      DialogTabLayoutPanel tabPanel = new DialogTabLayoutPanel("Job Launcher");
      tabPanel.add(clusterControls_, "Launcher Options");
      tabPanel.add(envControls_, "Environment");
      tabPanel.setWidth("485px");
      tabPanel.setHeight("500px");
      
      // If no script selected and source code not supplied, select the
      // Environment tab so user can select a script, otherwise show the
      // launcher settings tab.
      int defaultTab = 0; // Launcher Options
      if (code_ == null && StringUtil.isNullOrEmpty(envControls_.scriptPath()))
      {
         defaultTab = 1;  // Environment
      }
      tabPanel.selectTab(defaultTab);
      return tabPanel;
   }

   private String transformPath(String path, JsArray<SessionServerPathMapping> pathMappings)
   {
      // ensure there are no trailing path characters on the path
      // to ensure the below algorithm spits out a well-formed path without extra slashes
      path = path.replaceFirst("\\/$", ""); // posix path character
      path = path.replaceFirst("\\\\$", ""); // windows path character

      Debug.log("Path is " + path);

      // reverse sort the path mappings to ensure that the deepest matching path is used for the transform
      // otherwise, we could incorrectly transform the path
      // ex: both ~/test and ~/test/Documents would match the transform ~/test/Documents/test.R
      ArrayList<SessionServerPathMapping> mappings = new ArrayList<>();
      for (int i = 0; i < pathMappings.length(); ++i)
      {
         SessionServerPathMapping mapping = pathMappings.get(i);
         mappings.add(mapping);
      }

      mappings.sort((mapping, otherMapping) ->
      {
         return otherMapping.getLocalPath().compareTo(mapping.getLocalPath());
      });

      for (SessionServerPathMapping mapping : mappings)
      {
         String localPath = mapping.getLocalPath();

         if (StringUtil.isSubsequence(path, localPath))
         {
            Debug.log("Script path " + path + " is a subsequence of " + localPath);

            String remotePath = mapping.getRemotePath();

            Debug.log("Remote path is " + remotePath);
            path = path.replace(localPath, remotePath);
            Debug.log("New scriptPath is " + path);
            break;
         }
      }

      return path;
   }
   
   private final String code_;
   private final String user_;
   private SessionServer sessionServer_;
   private JobLauncherEnvironmentControls envControls_;
   private JobLauncherClusterControls clusterControls_;
}
