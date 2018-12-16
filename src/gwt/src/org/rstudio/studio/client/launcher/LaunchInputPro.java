/*
 * LaunchInputPro.java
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
package org.rstudio.studio.client.launcher;

import jsinterop.annotations.JsPackage;
import jsinterop.annotations.JsType;

/**
 * Parameters loaded into launcher.ui control
 */
@JsType(namespace = JsPackage.GLOBAL, name = "LaunchInput")
public class LaunchInputPro
{
   public String default_name;
   public boolean show_non_interactive_clusters;
   public LaunchSpecPro launch_spec;
}

//   interface LaunchSpec {
//      cluster: string;
//      container_image: string;
//      placement_constraints: Array<PlacementConstraint>;
//      queues: Array<string>;
//      name: string;
//      resource_limits: Array<ResourceLimit>;
//   }
