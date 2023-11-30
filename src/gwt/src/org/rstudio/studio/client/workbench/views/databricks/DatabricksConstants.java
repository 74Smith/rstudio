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
     * Translated "Required Databricks Connect dependencies are not installed.".
     *
     * @return translated "Required Databricks Connect dependencies are not installed."
     */
    @DefaultMessage("Required Databricks Connect dependencies are not installed.")
    @Key("databricksConnectDependenciesNotInstalled")
    String databricksConnectDependenciesNotInstalled();

    /**
     * Translated "In order to create a new Databricks connection, the required dependencies must be installed.".
     *
     * @return translated "In order to create a new Databricks connection, the required dependencies must be installed."
     */
    @DefaultMessage("In order to create a new Databricks connection, the required dependencies must be installed.")
    @Key("databricksConnectDependenciesNotInstalledDetail")
    String databricksConnectDependenciesNotInstalledDetail();

    /**
     * Translated "Install Dependencies".
     * 
     * @return translated "Install Dependencies"
     */
    @DefaultMessage("Install Dependencies")
    @Key("databricksPaneInstallDependencies")
    String databricksPaneInstallDependencies();

    /**
     * Translated "Preparing Databricks Connection Info...".
     * 
     * @return translated "Preparing Databricks Connection Info..."
     */
    @DefaultMessage("Preparing Databricks Connection Info...")
    @Key("databricksPreparingConnectionInfo")
    String databricksPreparingConnectionInfo();

    /**
     * Translated "Failed to create Databricks Connection dialog".
     * 
     * @return translated "Failed to create Databricks Connection dialog"
     */
    @DefaultMessage("Failed to create Databricks Connection dialog")
    @Key("databricksFailedToCreateConnectionDialog")
    String databricksFailedToCreateConnectionDialog();

    /**
     * Translated "Restart R Session".
     * 
     * @return translated "Restart R Session"
     */
    @DefaultMessage("Restart R Session")
    @Key("databricksRestartRSession")
    String databricksRestartRSession();

    /**
     * Translated "To complete dependency installation, the R Session needs to be restarted before creating a new Databricks connection. Restart now?".
     * 
     * @return translated "To complete dependency installation, the R Session needs to be restarted before creating a new Databricks connection. Restart now?"
     */
    @DefaultMessage("Restart R Session")
    @Key("databricksRestartRSessionDetail")
    String databricksRestartRSessionDetail();

    /**
     * Translated "New Databricks Connection for \"{0}\"".
     * @param clusterName Name of cluster to connect to
     * @return translated "New Databricks Connection for \"{0}\""
     */
    @DefaultMessage("New Databricks Connection for \"{0}\"")
    @Key("databricksNewConnectionForCluster")
    String databricksNewConnectionForCluster(String clusterName);

    /**
     * Translated "<p>The Databricks pane may be missing authentication information.</p><p>Set the <code>DATABRICKS_HOST</code> and <code>DATABRICKS_TOKEN</code> environment variables.</p>".
     * @return translated "<p>The Databricks pane may be missing authentication information.</p><p>Set the <code>DATABRICKS_HOST</code> and <code>DATABRICKS_TOKEN</code> environment variables.</p>"
     */
    @DefaultMessage("<p>The Databricks pane may be missing authentication information.</p><p>Set the <code>DATABRICKS_HOST</code> and <code>DATABRICKS_TOKEN</code> environment variables.</p>")
    @Key("databricksMissingAuthentication")
    String databricksMissingAuthentication();

    /**
     * Translated "<p>The Databricks pane may be missing authentication information.</p><p><a target=\"_blank\" href=\"https://docs.posit.co/ide/server-pro/user/\">Learn more</a> about how to configure your R environment.</p>".
     * @return translated "<p>The Databricks pane may be missing authentication information.</p><p><a target=\"_blank\" href=\"https://docs.posit.co/ide/server-pro/user/\">Learn more</a> about how to configure your R environment.</p>"
     */
    @DefaultMessage("<p>The Databricks pane may be missing authentication information.</p><p><a target=\"_blank\" href=\"https://docs.posit.co/ide/server-pro/user/\">Learn more</a> about how to configure your R environment.</p>")
    @Key("databricksMissingOAuth")
    String databricksMissingOAuth();

    /**
     * Translated "<p>Your <code>DATABRICKS_TOKEN</code> may be invalid or expired.</p><p>Verify that your <code>DATABRICKS_TOKEN</code> environment variable is set to a valid token, then reload RStudio.</p>".
     * @return translated "<p>Your <code>DATABRICKS_TOKEN</code> may be invalid or expired.</p><p>Verify that your <code>DATABRICKS_TOKEN</code> environment variable is set to a valid token, then reload RStudio.</p>"
     */
    @DefaultMessage("<p>Your <code>DATABRICKS_TOKEN</code> may be invalid or expired.</p><p>Verify that your <code>DATABRICKS_TOKEN</code> environment variable is set to a valid token, then reload RStudio.</p>")
    @Key("databricksInvalidToken")
    String databricksInvalidToken();

    /**
     * Translated "Using \"{0}\"".
     * @param clusterName Name of cluster to connect to
     * @return translated "New Databricks Connection for \"{0}\""
     */
    @DefaultMessage("Using \"{0}\"")
    @Key("databricksUsingDatabricksConnect")
    String databricksUsingDatabricksConnect(String databricksConnectName);
}
