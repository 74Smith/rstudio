/*
 * SharedProjectPro.java
 *
 * Copyright (C) 2009-15 by RStudio, Inc.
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
package org.rstudio.studio.client.projects;

import org.rstudio.core.client.command.CommandBinder;
import org.rstudio.core.client.command.Handler;
import org.rstudio.studio.client.projects.ui.prefs.ProjectPreferencesDialog;
import org.rstudio.studio.client.workbench.commands.Commands;

import com.google.inject.Inject;
import com.google.inject.Provider;
import com.google.inject.Singleton;

@Singleton
public class SharedProjectPro extends SharedProject
{
   public interface Binder extends CommandBinder<Commands, SharedProjectPro> {}

   @Inject
   public SharedProjectPro(Commands commands, 
                           Binder binder,
                           Provider<Projects> pProjects) {
      binder.bind(commands, this);
      pProjects_ = pProjects;
   }
   
   @Handler
   public void onShareProject()
   {
      pProjects_.get().showProjectOptions(ProjectPreferencesDialog.SHARING);
   }
   
   private Provider<Projects> pProjects_;
}
