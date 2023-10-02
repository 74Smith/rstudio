/*
 * DatabricksConstants.java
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

public interface DatabricksConstants extends com.google.gwt.i18n.client.Messages {

    /**
     * Translated "Databricks".
     *
     * @return translated "Databricks"
     */
    @DefaultMessage("Databricks")
    @Key("databricksTitle")
    String databricksTitle();

    /**
     * Translated "Required Databricks Pane dependencies are not installed.".
     *
     * @return translated "Required Databricks Pane dependencies are not installed."
     */
    @DefaultMessage("Required Databricks Pane dependencies are not installed.")
    @Key("databricksPaneDependenciesNotInstalled")
    String databricksPaneDependenciesNotInstalled();

    /**
     * Translated "Install Dependencies".
     * 
     * @return translated "Install Dependencies"
     */
    @DefaultMessage("Install Dependencies")
    @Key("databricksPaneInstallDependencies")
    String databricksPaneInstallDependencies();
}
