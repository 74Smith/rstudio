/*
 * JobContainerUser.java
 *
 * Copyright (C) 2009-19 by RStudio, PBC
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

import com.google.gwt.core.client.JavaScriptObject;
import com.google.gwt.core.client.JsArrayInteger;

public class JobContainerUser extends JavaScriptObject
{
   protected JobContainerUser()
   {
   }

   public final native String username() /*-{
      return this.username;
   }-*/;

   public final native int runAsUserId() /*-{
      return this.run_as_user_id;
   }-*/;

   public final native int runAsGroupId() /*-{
      return this.run_as_group_id;
   }-*/;

   public final native JsArrayInteger supplementalGroupIds() /*-{
      return this.supplemental_group_ids;
   }-*/;

   public final native String homeDir() /*-{
      return this.home_dir;
   }-*/;
}
