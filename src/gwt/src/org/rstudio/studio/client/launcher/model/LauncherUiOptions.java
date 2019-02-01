/*
 * LauncherUiOptions.java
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
package org.rstudio.studio.client.launcher.model;

import jsinterop.annotations.JsPackage;
import jsinterop.annotations.JsType;

@JsType(isNative = true, namespace = JsPackage.GLOBAL, name = "Object")
public class LauncherUiOptions
{
   public String fieldset_class;
   public String form_group_class;
   public String link_label_class;
   public String input_addon_class;
   public String input_hint_class;
   public String input_hint_error_class;
   public String job_name_label;
   public String job_name_placeholder;
   public String label_class;
   public String select_class;
   public boolean show_legend;
   public boolean table_layout;
   public String textbox_class;
   public String textbox_error_class;
}
