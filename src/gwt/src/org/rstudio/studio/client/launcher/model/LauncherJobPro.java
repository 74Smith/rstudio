/*
 * LauncherJobPro.java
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
package org.rstudio.studio.client.launcher.model;

import jsinterop.annotations.JsPackage;
import jsinterop.annotations.JsType;

/**
 * Job description consumed and emitted by the Job Launcher REST APIs
 */
@JsType(isNative = true, namespace = JsPackage.GLOBAL, name = "Object")
public class LauncherJobPro
{
   public String[] args;
   public String cluster;
   public String command;
   public JobConfigPro[] config;
   public ContainerPro container;
   public EnvironmentValuePro[] environment;
   public String exe;
   public int exitCode;
   public ExposedPortPro[] exposedPorts;
   public String host;
   public String id;
   public String lastUpdateTime;
   public MountPro[] mounts;
   public String name;
   public int pid;
   public PlacementConstraintPro[] placementConstraints;
   public String[] queues;
   public ResourceLimitPro[] resourceLimits;
   public String status;
   public String statusMessage;
   public String stderrFile;
   public String stdin;
   public String stdoutFile;
   public String submissionTime;
   public String[] tags;
   public String user;
   public String workingDirectory;
}
