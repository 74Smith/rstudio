/*
 * JobLauncherDialogPro.java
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

import java.util.ArrayList;

import org.rstudio.core.client.ElementIds;
import org.rstudio.core.client.JSON;
import org.rstudio.core.client.SessionServer;
import org.rstudio.core.client.SessionServerPathMapping;
import org.rstudio.core.client.StringUtil;
import org.rstudio.core.client.files.FileSystemItem;
import org.rstudio.core.client.theme.DialogTabLayoutPanel;
import org.rstudio.core.client.widget.ModalDialog;
import org.rstudio.core.client.widget.OperationWithInput;
import org.rstudio.core.client.widget.VerticalFlexPanel;
import org.rstudio.studio.client.RStudioGinjector;
import org.rstudio.studio.client.application.model.RVersionSpec;
import org.rstudio.studio.client.application.model.RVersionsInfo;
import org.rstudio.studio.client.launcher.model.AdaptObject;
import org.rstudio.studio.client.launcher.model.Container;
import org.rstudio.studio.client.launcher.model.EnvironmentValue;
import org.rstudio.studio.client.launcher.model.LaunchSpec;
import org.rstudio.studio.client.launcher.model.LauncherJob;
import org.rstudio.studio.client.workbench.model.SessionInfo;
import org.rstudio.studio.client.workbench.views.jobs.model.LaunchProfile;

import com.google.gwt.aria.client.Roles;
import com.google.gwt.core.client.JsArray;
import com.google.gwt.safehtml.shared.SafeHtmlBuilder;
import com.google.gwt.user.client.ui.SimplePanel;
import com.google.gwt.user.client.ui.Widget;

public class JobLauncherDialogPro extends ModalDialog<LauncherJob>
{
   public JobLauncherDialogPro(String caption,
                               JobLauncherDialog.JobSource source,
                               String userName,
                               FileSystemItem scriptPath,
                               RVersionsInfo rVersionsInfo,
                               OperationWithInput<LauncherJob> operation)
   {
      this(caption, source, userName, scriptPath, rVersionsInfo, scriptPath.getParentPath(), null, operation, "../..", null);
   }

   public JobLauncherDialogPro(String caption,
                               JobLauncherDialog.JobSource source,
                               String userName,
                               FileSystemItem scriptPath,
                               RVersionsInfo rVersionsInfo,
                               OperationWithInput<LauncherJob> operation,
                               String rpcUrlPrefix,
                               SessionServer server)
   {
      this(caption, source, userName, scriptPath, rVersionsInfo, scriptPath.getParentPath(), null, operation, rpcUrlPrefix, server);
   }

   public JobLauncherDialogPro(String caption,
                               JobLauncherDialog.JobSource source,
                               String userName,
                               FileSystemItem scriptPath,
                               RVersionsInfo rVersionsInfo,
                               FileSystemItem workingDir,
                               String code,
                               OperationWithInput<LauncherJob> operation)
   {
      this(caption, source, userName, scriptPath, rVersionsInfo, workingDir, code, operation, "../..", null);
   }

   public JobLauncherDialogPro(String caption,
                               JobLauncherDialog.JobSource source,
                               String userName,
                               FileSystemItem scriptPath,
                               RVersionsInfo rVersionsInfo,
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

      LaunchSpec sessionLaunchSpec = null;
      if (RStudioGinjector.INSTANCE.getSession().getSessionInfo().getLaunchParameters() != null)
      {
         sessionLaunchSpec = AdaptObject.asLaunchSpec(
            RStudioGinjector.INSTANCE.getSession().getSessionInfo().getLaunchParameters());
      }

      envControls_ = new JobLauncherEnvironmentControls(browseButtonDisabled, rVersionsInfo);
      clusterControls_ = new JobLauncherClusterControls(jobName, rpcUrlPrefix,
                                                        sessionLaunchSpec);

      infoContainer_ = new SimplePanel();
      infoContainer_.getElement().getStyle().setOpacity(0.5);

      if (scriptPath != null)
         envControls_.setScriptPath(scriptPath);

      if (workingDir != null)
         envControls_.setWorkingDir(workingDir);

      if (code != null)
         envControls_.hideScript();

      code_ = code;
      user_ = userName;

      setOkButtonCaption("Start");

      updateLaunchSpec(sessionLaunchSpec);
      
   }

   private void updateLaunchSpec(LaunchSpec sessionLaunchSpec) 
   {

      // build info html
      SafeHtmlBuilder sb = new SafeHtmlBuilder();
      sb.appendHtmlConstant("<div>Current Environment</div>");
      sb.appendHtmlConstant("<div style='display: flex'>");
      sb.appendHtmlConstant("<div style='width: 1em'></div>");

      sb.appendHtmlConstant("<div>");
      if (sessionLaunchSpec == null)
      {
         sb.appendHtmlConstant("<div>No cluster</div>");
      }
      else 
      {
         if (!StringUtil.isNullOrEmpty(sessionLaunchSpec.container_image))
         {
            sb.appendHtmlConstant("<div>");
            sb.appendEscaped(sessionLaunchSpec.cluster);
            sb.appendHtmlConstant("</div>");
         }

         if (!StringUtil.isNullOrEmpty(sessionLaunchSpec.container_image))
         {
            sb.appendHtmlConstant("<div>");
            sb.appendEscaped(sessionLaunchSpec.container_image);
            sb.appendHtmlConstant("</div>");
         }

         if (!StringUtil.isNullOrEmpty(sessionLaunchSpec.resource_profile))
         {
            sb.appendHtmlConstant("<div>");
            sb.appendEscaped("Resource Profile: " + sessionLaunchSpec.resource_profile);
            sb.appendHtmlConstant("</div>");
         }
      }

      sb.appendHtmlConstant("<div>");
      sb.appendEscaped("R " + RStudioGinjector.INSTANCE.getSession().getSessionInfo().getRVersionsInfo().getRVersion());
      sb.appendHtmlConstant("</div>");

      sb.appendHtmlConstant("</div>"); // closes info sub-container
      sb.appendHtmlConstant("</div>"); // closes the flex container

      infoContainer_.getElement().setInnerSafeHtml(sb.toSafeHtml());
   }

   @Override
   protected LauncherJob collectInput()
   {
      // Either code or a non-empty script is required to launch a job.
      if (code_ == null && envControls_.scriptPath().isEmpty())
         return null;

      // build up launcher job definition based on UI selections
      boolean transformPaths = sessionServer_ != null &&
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

      RVersionSpec rVersion = envControls_.getRVersion();

      if (!StringUtil.isNullOrEmpty(rVersion.getModule()))
      {
         EnvironmentValue module = new EnvironmentValue();
         module.name = "RSTUDIO_R_MODULE";
         module.value = rVersion.getModule();
         jobSpec.setEnvironmentValue(module);
      }
      
      // Used by rstudioapi to detect which jobs are Workbench jobs
      jobSpec.setEnvironmentValue(EnvironmentValue.create("RSTUDIO_WORKBENCH_JOB", "1"));

      String workingDir = envControls_.workingDir();
      if (transformPaths)
      {
         workingDir = transformPath(workingDir, sessionServer_.getPathMappings());
      }

      if (!StringUtil.isNullOrEmpty(launcherSpec.resource_profile))
      {
         jobSpec.resourceProfile = launcherSpec.resource_profile;
      }

      // Use the new supervisor binary for scripts if enabled.
      SessionInfo sessionInfo = RStudioGinjector.INSTANCE.getSession().getSessionInfo();
      if (envControls_.includeAuditDetails() || sessionInfo.getJobSupervisorEnabled()) {
         ArrayList<String> args = new ArrayList<String>();
         args.add("--forward-environment=1");
         args.add("--working-dir");
         args.add(workingDir);

         if (sessionInfo.getJobSupervisorEnabled())
         {
            if (envControls_.shareCredentials())
            {
               if (!sessionInfo.getAwsRoleArn().isEmpty())
               {
                  args.add("--aws-role-arn");
                  args.add(sessionInfo.getAwsRoleArn());
                  args.add("--aws-role-session-name");
                  args.add(sessionInfo.getAwsRoleSessionName());
               }
               if (!sessionInfo.getSnowflakeRole().isEmpty())
               {
                  args.add("--snowflake-role");
                  args.add(sessionInfo.getSnowflakeRole());
                  args.add("--snowflake-account");
                  args.add(sessionInfo.getSnowflakeAccount());
               }
               if (!sessionInfo.getDatabricksInstance().isEmpty())
               {
                  args.add("--databricks-instance");
                  args.add(sessionInfo.getDatabricksInstance());
               }
            }
         }

         LaunchProfile profile = LaunchProfile.create(
            user_, LaunchProfile.LaunchProfileKind.R_SCRIPT);

         if (!StringUtil.isNullOrEmpty(rVersion.getRHome()))
         {
            profile.executablePath = rVersion.getRHome() + "/bin/R";
         }
         else
         {
            profile.executablePath = "R";
         }

         if (code_ == null)
         {
            String scriptPath = envControls_.scriptPath();
            if (transformPaths)
            {
               scriptPath = transformPath(scriptPath, sessionServer_.getPathMappings());
            }
            
            profile.config.args = new String[]{
               "--no-echo", "--no-save", "--no-restore", "-f", scriptPath,
            };
            jobSpec.tags = new String[] {
               "rstudio-r-script-job:" + scriptPath,
               "pwb-needs-supervisor",
               "job-runtime-env:R"
            };
         }
         else
         {
            profile.config.args = new String[]{
               "--no-echo", "--no-save", "--no-restore",
            };
            profile.config.stdInput = code_;
            jobSpec.tags = new String[] {
               "rstudio-r-code-job",
               "pwb-needs-supervisor",
               "job-runtime-env:R"
            };
         }

         jobSpec.exe = "/usr/lib/rstudio-server/bin/pwb-supervisor";
         jobSpec.args = args.toArray(new String[0]);
         jobSpec.stdin = JSON.stringify(profile);
         jobSpec.audited = envControls_.includeAuditDetails();

         return jobSpec;
      } else {
         String rCommand = getLaunchRCommand(workingDir, rVersion);

         if (code_ == null)
         {
            String scriptPath = envControls_.scriptPath(); 
            if (!scriptPath.isEmpty())
            {
               if (transformPaths)
               {
                  scriptPath = transformPath(scriptPath, sessionServer_.getPathMappings());
               }
   
   
               scriptPath = StringUtil.escapeBashPath(scriptPath,
                                                      false /*encodeLeadingTilde*/);
               jobSpec.tags = new String[] {
                  "rstudio-r-script-job:" + scriptPath,
                  "job-runtime-env:R"
               };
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
   
         jobSpec.exe = "/bin/bash";
         
         return jobSpec;
      }
   }

   /**
   * Constructs a shell command to start R
   *
   * @param workingDir The working directory to start R in
   *
   * @param version The version of R to start
   *
   * @return A string containing the shell command
   */
   private String getLaunchRCommand(String workingDir, RVersionSpec version)
   {
      StringBuilder rCommand = new StringBuilder();


      if (!StringUtil.isNullOrEmpty(workingDir))
      {
         rCommand.append("cd ");
         rCommand.append(StringUtil.escapeBashPath(workingDir, false /*encodeLeadingTilde*/));
         rCommand.append(" && ");
      }

      if (version != null)
      {
         if (!StringUtil.isNullOrEmpty(version.getModule()))
         {
            // Module versions require loading /etc/profile and the RSTUDIO_R_MODULE_SCRIPT
            rCommand.append("if test -e /etc/profile; then source /etc/profile; fi; ");
            rCommand.append("if test -e ${RSTUDIO_R_MODULE_SCRIPT} ; ");
            rCommand.append("then source ${RSTUDIO_R_MODULE_SCRIPT}; ");
            rCommand.append("else echo 'WARNING: Could not locate module init script'; fi; ");
            rCommand.append("module load ${RSTUDIO_R_MODULE}; ");
         }
         else if (!StringUtil.isNullOrEmpty(version.getRHome()))
         {
            rCommand.append(StringUtil.escapeBashPath(version.getRHome(),
                                                      false /*encodeLeadingTilde*/));
            rCommand.append("/bin/");
         }
      }

      rCommand.append("R --no-echo --no-save --no-restore");

      return rCommand.toString();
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
      VerticalFlexPanel vertPanel = new VerticalFlexPanel();
      DialogTabLayoutPanel tabPanel = new DialogTabLayoutPanel("Workbench Jobs");
      tabPanel.addWidgetPanel(clusterControls_, "Workbench Job Options", ElementIds.JOB_LAUNCHER_PRO_OPTIONS);
      tabPanel.addWidgetPanel(envControls_, "Environment", ElementIds.JOB_LAUNCHER_PRO_ENVIRONMENT);
      tabPanel.getElement().getStyle().setProperty("flex", "1 1 auto");
      vertPanel.setWidth("485px");
      vertPanel.setHeight("500px");

      // If no script selected and source code not supplied, select the
      // Environment tab so user can select a script, otherwise show the
      // Workbench Job options tab.
      int defaultTab = 0; // Workbench Job Options
      if (code_ == null && StringUtil.isNullOrEmpty(envControls_.scriptPath()))
      {
         defaultTab = 1;  // Environment
      }
      tabPanel.selectTab(defaultTab);

      vertPanel.add(tabPanel);
      vertPanel.add(infoContainer_);

      return vertPanel;
   }

   private String transformPath(String path, JsArray<SessionServerPathMapping> pathMappings)
   {
      if (StringUtil.isNullOrEmpty(path))
         return path;

      // ensure there are no trailing path characters on the path
      // to ensure the below algorithm spits out a well-formed path without extra slashes
      path = path.replaceFirst("\\/$", ""); // posix path character
      path = path.replaceFirst("\\\\$", ""); // windows path character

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

            String remotePath = mapping.getRemotePath();
            path = path.replace(localPath, remotePath);
            break;
         }
      }

      return path;
   }

   private final String code_;
   private final String user_;
   private final SessionServer sessionServer_;
   private final JobLauncherClusterControls clusterControls_;
   private final JobLauncherEnvironmentControls envControls_;
   private final SimplePanel infoContainer_;
}
