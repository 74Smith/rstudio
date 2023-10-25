/*
 * DatabricksTab.java
 *
 * Copyright (C) 2023 by Posit Software, PBC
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
package org.rstudio.studio.client.workbench.views.databricks;

import com.google.gwt.core.client.GWT;
import com.google.inject.Inject;

import org.rstudio.core.client.command.CommandBinder;
import org.rstudio.core.client.command.Handler;
import org.rstudio.studio.client.application.events.EventBus;
import org.rstudio.studio.client.workbench.commands.Commands;
import org.rstudio.studio.client.workbench.model.Session;
import org.rstudio.studio.client.workbench.prefs.model.UserPrefs;
import org.rstudio.studio.client.workbench.ui.DelayLoadTabShim;
import org.rstudio.studio.client.workbench.ui.DelayLoadWorkbenchTab;
import org.rstudio.studio.client.workbench.views.databricks.model.DatabricksEvent;

public class DatabricksTab extends DelayLoadWorkbenchTab<DatabricksPresenter>
{
   public abstract static class Shim 
        extends DelayLoadTabShim<DatabricksPresenter, DatabricksTab>
        implements DatabricksEvent.Handler
   {
      @Handler public abstract void onActivateDatabricks();
   }
   
   public interface Binder extends CommandBinder<Commands, DatabricksTab.Shim> {}

   @Inject
   public DatabricksTab(final Shim shim, 
                        Binder binder,
                        Commands commands,
                        UserPrefs prefs,
                        EventBus events,
                        Session session)
   {
      super(constants_.databricksTitle(), shim);
      shim_ = shim;
      session_ = session;
      prefs_ = prefs;

      binder.bind(commands, shim_);
      events.addHandler(DatabricksEvent.TYPE, shim_);
      if (isSuppressed())
      {
         commands.activateDatabricks().remove();
      }
   }

   @Override
   public boolean isSuppressed()
   {
      return !session_.getSessionInfo().getDatabricksEnabled() || !prefs_.databricksPaneEnabled().getValue();
   }

   private final Shim shim_;
   private final Session session_;
   private final UserPrefs prefs_;
   private static final DatabricksConstants constants_ = GWT.create(DatabricksConstants.class);
}
