/*
 * DatabricksMessageMethod.java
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

public final class DatabricksMessageMethod {
    public static final String DATABRICKS_RPC_PREFIX = "databricks-ui-";
    public static final String INIT = DATABRICKS_RPC_PREFIX + "init";
    public static final String THEME = DATABRICKS_RPC_PREFIX + "theme";
    public static final String DIALOG = DATABRICKS_RPC_PREFIX + "dialog";
    public static final String NEW_CONNECTION = DATABRICKS_RPC_PREFIX + "new-connection";
    public static final String CURRENT_CONNECTIONS = DATABRICKS_RPC_PREFIX + "current-connections";
    public static final String LIST_CLUSTERS = DATABRICKS_RPC_PREFIX + "list-clusters";
    public static final String START_CLUSTER = DATABRICKS_RPC_PREFIX + "start-cluster";
    public static final String STOP_CLUSTER = DATABRICKS_RPC_PREFIX + "stop-cluster";
    public static final String GET_POLICY = DATABRICKS_RPC_PREFIX + "get-policy";
    public static final String LIST_POLICIES = DATABRICKS_RPC_PREFIX + "list-policies";
    public static final String LIST_SPARK_VERSIONS = DATABRICKS_RPC_PREFIX + "list-spark-versions";
    public static final String SET_POLLING_INTERVAL = DATABRICKS_RPC_PREFIX + "set-polling-interval";
    public static final String RESTART_POLLING = DATABRICKS_RPC_PREFIX + "restart-polling";
    public static final String STOP_POLLING = DATABRICKS_RPC_PREFIX + "stop-polling";
}
