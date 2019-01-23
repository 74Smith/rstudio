/*
 * RStudioGinjectorPro.java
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
package org.rstudio.studio.client;

import com.google.gwt.core.client.GWT;
import com.google.gwt.inject.client.GinModules;
import com.google.gwt.inject.client.Ginjector;
import org.rstudio.studio.client.workbench.views.jobs.model.JobLauncherServerOperationsPro;

@GinModules(RStudioGinModuleOverlay.class)
public interface RStudioGinjectorPro extends Ginjector
{
   public static final RStudioGinjectorPro INSTANCE = GWT.create(RStudioGinjectorPro.class);
   
   JobLauncherServerOperationsPro getJobLauncherServerOperationsPro();
}
