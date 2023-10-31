/*
 * RStudioGinModuleOverlay.java
 *
 * Copyright (C) 2022 by Posit Software, PBC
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
package org.rstudio.studio.client;

import com.google.gwt.inject.client.assistedinject.GinFactoryModuleBuilder;
import org.rstudio.studio.client.application.ApplicationTutorialApi;
import org.rstudio.studio.client.application.ApplicationTutorialApiPro;
import org.rstudio.studio.client.application.model.ProductEditionInfo;
import org.rstudio.studio.client.application.model.ProductEditionInfoPro;
import org.rstudio.studio.client.projects.ProjectOpener;
import org.rstudio.studio.client.projects.ProjectOpenerPro;
import org.rstudio.studio.client.projects.SharedProject;
import org.rstudio.studio.client.projects.SharedProjectPro;
import org.rstudio.studio.client.projects.ui.prefs.ProjectSharingPreferencesPane;
import org.rstudio.studio.client.projects.ui.prefs.ProjectSharingPreferencesPanePro;
import org.rstudio.studio.client.server.remote.RemoteServer;
import org.rstudio.studio.client.server.remote.RemoteServerPro;
import org.rstudio.studio.client.workbench.WorkbenchNewSession;
import org.rstudio.studio.client.workbench.WorkbenchNewSessionPro;
import org.rstudio.studio.client.workbench.model.SessionOpener;
import org.rstudio.studio.client.workbench.model.SessionOpenerPro;
import org.rstudio.studio.client.workbench.ui.PaneManager;
import org.rstudio.studio.client.workbench.views.databricks.DatabricksPane;
import org.rstudio.studio.client.workbench.views.databricks.DatabricksPresenter;
import org.rstudio.studio.client.workbench.views.databricks.DatabricksTab;
import org.rstudio.studio.client.workbench.views.databricks.model.DatabricksServerOperations;
import org.rstudio.studio.client.workbench.views.jobs.model.JobLauncherServerOperationsPro;
import org.rstudio.studio.client.workbench.views.jobs.model.LauncherJobManager;
import org.rstudio.studio.client.workbench.views.jobs.model.LauncherJobManagerPro;
import org.rstudio.studio.client.workbench.views.jobs.view.LauncherJobItemFactory;
import org.rstudio.studio.client.workbench.views.jobs.view.LauncherJobsList;
import org.rstudio.studio.client.workbench.views.jobs.view.LauncherJobsPaneWidgets;
import org.rstudio.studio.client.workbench.views.jobs.view.LauncherJobsPaneWidgetsPro;
import org.rstudio.studio.client.workbench.views.jobs.view.LauncherJobsSortOrder;
import org.rstudio.studio.client.workbench.views.source.editors.text.CollabEditor;
import org.rstudio.studio.client.workbench.views.source.editors.text.CollabEditorPro;

public class RStudioGinModuleOverlay extends RStudioGinModule
{
   @Override
   protected void configure()
   {
      super.configure();

      bind(CollabEditor.class).to(CollabEditorPro.class);
      bind(SharedProject.class).to(SharedProjectPro.class);
      bind(ProjectOpener.class).to(ProjectOpenerPro.class);
      bind(ProjectSharingPreferencesPane.class).to(
            ProjectSharingPreferencesPanePro.class);
      bind(ApplicationTutorialApi.class).to(ApplicationTutorialApiPro.class);
      bind(WorkbenchNewSession.class).to(WorkbenchNewSessionPro.class);
      bind(ProductEditionInfo.class).to(ProductEditionInfoPro.class);
      bind(LauncherJobManager.class).to(LauncherJobManagerPro.class).asEagerSingleton();
      bind(RemoteServer.class).to(RemoteServerPro.class);
      bind(JobLauncherServerOperationsPro.class).to(RemoteServerPro.class);
      bind(SessionOpener.class).to(SessionOpenerPro.class);
      bind(LauncherJobsPaneWidgets.class).to(LauncherJobsPaneWidgetsPro.class);
      bind(LauncherJobsList.SortOrder.class).to(LauncherJobsSortOrder.class);
      bind(DatabricksServerOperations.class).to(RemoteServerPro.class);
      bind(DatabricksPresenter.Display.class).to(DatabricksPane.class);

      bindTab(PaneManager.DATABRICKS_PANE, DatabricksTab.class);

      install(new GinFactoryModuleBuilder().build(LauncherJobItemFactory.class));
   }
}
