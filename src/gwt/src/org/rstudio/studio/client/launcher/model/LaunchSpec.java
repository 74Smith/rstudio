/*
 * LaunchSpec.java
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

import jsinterop.annotations.JsNullable;
import jsinterop.annotations.JsPackage;
import jsinterop.annotations.JsType;

/**
 * Launcher-settings returned by the launcher.js UI
 */
@JsType(isNative = true, namespace = JsPackage.GLOBAL, name = "Object")
public class LaunchSpec
{
   public String cluster;
   public String container_image;
   public String default_image;
   public String[] container_images;
   public PlacementConstraint[] placement_constraints;
   public String[] queues;
   public String name;
   public ResourceLimit[] resource_limits;
   @JsNullable public String resource_profile;
}
