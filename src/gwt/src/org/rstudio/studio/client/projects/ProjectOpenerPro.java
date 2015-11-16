/*
 * ProjectOpenerPro.java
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

import org.rstudio.core.client.files.FileSystemContext;
import org.rstudio.core.client.widget.ProgressOperationWithInput;
import org.rstudio.studio.client.RStudioGinjector;
import org.rstudio.studio.client.projects.model.ProjectsServerOperations;
import org.rstudio.studio.client.projects.model.OpenProjectParams;
import org.rstudio.studio.client.projects.ui.OpenSharedProjectDialog;

public class ProjectOpenerPro extends ProjectOpener
{
   @Override
   public void showOpenProjectDialog(
                  FileSystemContext fsContext,
                  ProjectsServerOperations server,
                  String defaultLocation,
                  int defaultType,
                  boolean showNewSession,
                  final ProgressOperationWithInput<OpenProjectParams> onCompleted)
   {
      if (RStudioGinjector.INSTANCE.getSession().getSessionInfo()
                                   .getAllowOpenSharedProjects())
      {
         OpenSharedProjectDialog dialog = new OpenSharedProjectDialog(fsContext,
               server, defaultType, showNewSession, onCompleted);
         if (defaultLocation != null)
            fsContext.cd(defaultLocation);
         else
            fsContext.refresh();
         dialog.showModal();
      }
      else
      {
         super.showOpenProjectDialog(fsContext, server, defaultLocation, 
               defaultType, showNewSession, onCompleted);
      }
   }
}
