/*
 * LauncherUi.java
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
package org.rstudio.studio.client.launcher.ui;

import com.google.gwt.core.client.GWT;
import com.google.gwt.dom.client.Element;
import jsinterop.annotations.JsMethod;
import jsinterop.annotations.JsOverlay;
import jsinterop.annotations.JsPackage;
import jsinterop.annotations.JsType;
import org.rstudio.core.client.Debug;
import org.rstudio.core.client.ExternalJavaScriptLoader;
import org.rstudio.core.client.StringUtil;
import org.rstudio.studio.client.RStudioGinjector;
import org.rstudio.studio.client.launcher.model.LaunchInput;
import org.rstudio.studio.client.launcher.model.LaunchSpec;
import org.rstudio.studio.client.launcher.model.LauncherJob;
import org.rstudio.studio.client.launcher.model.LauncherUiOptions;
import org.rstudio.studio.client.server.ServerError;
import org.rstudio.studio.client.server.ServerRequestCallback;
import org.rstudio.studio.client.server.remote.RemoteServerPro;

import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;
import java.util.function.Consumer;

/**
 * launcher.js wrapper
 */
@JsType(isNative= true, namespace = JsPackage.GLOBAL, name = "Object")
public class LauncherUi
{
   public native LaunchSpec getLaunchSpec();
   public native void setJobName(String name);
   public native String getJobName();

   @JsMethod(namespace = JsPackage.GLOBAL)
   public static native LauncherUi launcherUi(Element host,
                                              String rpcUrlPrefix,
                                              LaunchInput input,
                                              LauncherUiOptions options);

   @JsOverlay
   public static void load(Runnable ready)
   {
      load(ready, GWT.getHostPageBaseURL());
   }

   @JsOverlay
   public static void load(Runnable ready, String baseUrl)
   {
      launcherUiLoader = new ExternalJavaScriptLoader(baseUrl + "/launcher/js/launcher.js");
      launcherUiLoader.addCallback(ready::run);
   }
   
   @JsOverlay
   public static void newSessionJobName(String base, Consumer<String> name)
   {
      serverPro().getJobs(
            Arrays.asList("tags"),
            Arrays.asList("Pending", "Running"),
            Arrays.asList("rstudio-r-session"),
            new ServerRequestCallback<List<LauncherJob>>()
            {
               @Override
               public void onResponseReceived(List<LauncherJob> response)
               {
                  // build a list of session names from the session name tag
                  String sessionNameTag = "rstudio-r-session-name:";
                  List<String> sessionNames = new ArrayList<>();
                  for (LauncherJob job : response)
                  {
                     for (String tag: job.tags)
                     {
                        if (tag.startsWith(sessionNameTag))
                        {
                           String existingName = StringUtil.substring(tag, sessionNameTag.length());
                           if (!existingName.isEmpty())
                           {
                              sessionNames.add(existingName);
                           }
                           break;
                        }
                     }
                  }
                  
                  if (!sessionNames.stream().anyMatch(t -> StringUtil.equals(t, base)))
                  {
                     // If the base itself is unique, we're done
                     name.accept(base);
                     return;
                  }
                  
                  // Otherwise generate a name by appending a suffix
                  for (int suffix = 2; suffix < 1000; suffix++)
                  {
                     String candidate = base + " " + suffix;
                     if (!sessionNames.stream().anyMatch(t -> StringUtil.equals(t, candidate)))
                     {
                        name.accept(candidate);
                        return;
                     }
                  }
                  
                  // If we couldn't find any unique names, just re-use the base (this is incredibly unlikely)
                  name.accept(base);
               }
               
               @Override
               public void onError(ServerError error)
               {
                  Debug.logError(error);
                  name.accept(base);
               }
            });
   }

   @JsOverlay
   private static ExternalJavaScriptLoader launcherUiLoader;
   
   @JsOverlay
   private static RemoteServerPro serverPro()
   {
      return (RemoteServerPro) RStudioGinjector.INSTANCE.getServer();
   }

 }

