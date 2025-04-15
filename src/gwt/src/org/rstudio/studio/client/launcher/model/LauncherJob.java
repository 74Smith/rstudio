/*
 * LauncherJob.java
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
package org.rstudio.studio.client.launcher.model;

import jsinterop.annotations.JsOverlay;
import jsinterop.annotations.JsPackage;
import jsinterop.annotations.JsType;
import org.rstudio.core.client.StringUtil;

import java.util.stream.IntStream;

/**
 * Job description consumed and emitted by the Job Launcher REST APIs
 */
@JsType(isNative = true, namespace = JsPackage.GLOBAL, name = "Object")
public class LauncherJob
{
   public String[] args;
   public String cluster;
   public String command;
   public JobConfig[] config;
   public Container container;
   public EnvironmentValue[] environment;
   public String exe;
   public int exitCode;
   public ExposedPort[] exposedPorts;
   public String host;
   public String id;
   public String lastUpdateTime;
   public Mount[] mounts;
   public String name;
   public int pid;
   public PlacementConstraint[] placementConstraints;
   public String[] queues;
   public ResourceLimit[] resourceLimits;
   public String status;
   public String statusMessage;
   public String stderrFile;
   public String stdin;
   public String stdoutFile;
   public String submissionTime;
   public String[] tags;
   public String user;
   public String workingDirectory;
   public String resourceProfile;
   public boolean audited;
   
   @JsOverlay
   public final void setEnvironmentValue(EnvironmentValue envVar)
   {
      // FUTURE: Unlike JSNI, jsinterop doesn't expose JavaScript arrays as dynamic
      //         Java objects, only as fixed-size Java arrays. Probably should
      //         push this logic into the launcher.js code itself. Currently, though
      //         only the first case (null) is hit.
      if (environment == null)
      {
         environment = new EnvironmentValue[1];
         environment[0] = envVar;
         return;
      }
      
      // Deal with modifying an existing set of environment variables (e.g. if we allow
      // customization via the launcher UI)
      int iFound = IntStream.range(0, environment.length)
            .filter(i -> StringUtil.equals(envVar.name, environment[i].name))
            .findFirst()
            .orElse(-1);
      if (iFound == -1)
      {
         EnvironmentValue[] newEnv = new EnvironmentValue[environment.length + 1];
         for (int i = 0; i < environment.length; i++)
         {
            newEnv[i] = environment[i];
         }
         newEnv[environment.length] = envVar;
         environment = newEnv;
      }
      else
      {
         environment[iFound] = envVar;
      }
   }
}
