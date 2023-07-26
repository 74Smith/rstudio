/*
 * DatabricksStateConstants.java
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
package org.rstudio.studio.client.workbench.views.databricks.model;

import com.google.gwt.core.client.GWT;
import org.rstudio.studio.client.workbench.views.databricks.DatabricksConstants;

public class DatabricksStateConstants
{
   // reference: src/gwt/src/org/rstudio/studio/client/workbench/views/jobs/model/JobConstants.java

   public final static String stateDescription(int state)
   {
      return "state description";
   }
   private static final DatabricksConstants constants_ = GWT.create(DatabricksConstants.class);
}
