/*
 * SessionOpener.java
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
package org.rstudio.studio.client.workbench.model;

import org.rstudio.core.client.CommandWithArg;
import org.rstudio.core.client.StringUtil;
import org.rstudio.studio.client.RStudioGinjector;
import org.rstudio.studio.client.application.Application;
import org.rstudio.studio.client.application.ApplicationAction;
import org.rstudio.studio.client.application.model.ActiveSession;

public class SessionOpener
{
   /**
    * Prepare to navigate to a session URL.
    * @param session session to load
    * @param editExistingLauncherParams if true, shows launcher settings dialog even if we already
    *                                   have launcher settings for this session; otherwise only
    *                                   prompts if we don't have any launcher settings
    * @param navigate url to load
    */
   public void navigateToSession(ActiveSession session,
                                 boolean editExistingLauncherParams,
                                 CommandWithArg<String> navigate)
   {
      navigate.execute(session.getUrl());
   }
   
   /**
    * Switch to a session URL
    * @param nextSessionUrl session to switch to
    */
   public void switchSession(String nextSessionUrl)
   {
      // if we are switching projects then reload after a delay (to allow
      // the R session to fully exit on the server)
      if (!StringUtil.isNullOrEmpty(nextSessionUrl))
      {
         // forward any query string parameters (e.g. the edit_published
         // parameter might follow an action=switch_project)
         String query = ApplicationAction.getQueryStringWithoutAction();
         if (query.length() > 0)
            nextSessionUrl = nextSessionUrl + "?" + query;
         
         getApplication().navigateWindowWithDelay(nextSessionUrl);
      }
      else
      {
         getApplication().reloadWindowWithDelay(true);
      }
   }
   
   public Application getApplication()
   {
      return RStudioGinjector.INSTANCE.getApplication();
   }
}
