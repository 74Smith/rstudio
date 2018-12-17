/*
 * JobLaunchSpecPro.java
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
package org.rstudio.studio.client.workbench.views.jobs.model;

import jsinterop.annotations.JsType;

@JsType
public class JobLaunchSpecPro
{
   public String code;
   public String encoding;
   public String name;
   public String path;
   public String working_dir;
   
   public final native static JobLaunchSpecPro createScriptPathSpec(
         String name,
         String path,
         String encoding,
         String workingDir) /*-{
      return {
         "code": "",
         "encoding": encoding,
         "name": name,
         "path": path,
         "working_dir": workingDir
      };
   }-*/;
   
   public final native static JobLaunchSpecPro createCodeSpec(
         String name,
         String code,
         String workingDir) /*-{
      return {
         "code": code,
         "encoding": "",
         "name": name,
         "path": "",
         "working_dir": workingDir
      };
   }-*/;
}
