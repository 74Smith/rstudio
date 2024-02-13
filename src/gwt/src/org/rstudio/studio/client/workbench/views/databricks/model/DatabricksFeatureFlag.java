/*
 * DatabricksFeatureFlag.java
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

/**
 * These feature flags are used to set the Databricks UI initialization
 * parameters. They are used to enable/disable/hide features in the
 * Databricks UI via DatabricksInitResponseParams.
 * See the FeatureFlag type in posit-databricks-ui for more information.
 */
public final class DatabricksFeatureFlag {
    public static final String ENABLED = "enabled";
    public static final String DISABLED = "disabled";
    public static final String HIDDEN = "hidden";
}
