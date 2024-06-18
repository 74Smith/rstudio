/*
 * LaunchProfile.java
 *
 * Copyright (C) 2024 by Posit Software, PBC
 *
 * Unless you have received this program directly from Posit Software pursuant
 * to the terms of a commercial license agreement with Posit Software, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */
package org.rstudio.studio.client.workbench.views.jobs.model;

import jsinterop.annotations.JsOverlay;
import jsinterop.annotations.JsPackage;
import jsinterop.annotations.JsType;
import jsinterop.base.Js;
import jsinterop.base.JsPropertyMap;

import com.google.gwt.user.client.Random;

@JsType(isNative = true, namespace = JsPackage.GLOBAL, name = "Object")
public class LaunchProfile
{
   public SessionContext context;
   public String executablePath;
   public ProcessConfig config;

   @JsOverlay
   public static LaunchProfile create(String user, LaunchProfileKind kind)
   {
      LaunchProfile profile = new LaunchProfile();
      profile.config = new ProcessConfig();
      profile.config.environment = Js.cast(JsPropertyMap.of());
      profile.context = new SessionContext();
      profile.context.username = user;

      switch (kind) {
      case R_SCRIPT:
         profile.context.project = "00000" + "f468a750";
         break;
      }

      String digits = "0123456789abcdef";
      profile.context.id = "";
      for (int i = 0; i < 8; i++)
      {
         profile.context.id += digits.charAt(Random.nextInt(16));
      }

      return profile;
   }

   public static enum LaunchProfileKind
   {
      R_SCRIPT,
   }

   @JsType(isNative = true, namespace = JsPackage.GLOBAL, name = "Object")
   public static class SessionContext
   {
      public String id;
      public String username;
      public String project;
   }

   @JsType(isNative = true, namespace = JsPackage.GLOBAL, name = "Object")
   public static class ProcessConfig
   {
      public String[] args;
      public String stdInput;
      public JsPropertyMap<String> environment;
   }
}
