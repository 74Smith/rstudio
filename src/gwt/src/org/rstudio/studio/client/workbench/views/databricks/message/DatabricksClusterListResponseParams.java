/*
 * DatabricksClusterListResponseParams.java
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

package org.rstudio.studio.client.workbench.views.databricks.message;

import com.google.gwt.core.client.JavaScriptObject;

public class DatabricksClusterListResponseParams extends JavaScriptObject {
   protected DatabricksClusterListResponseParams() {}

   // For now, the cluster list is hard-coded.  We'll need to
   // make a call to the Databricks API to get the list of clusters.
   // The CURL request to list all clusters looks like this:
   //     curl --request GET "https://${DATABRICKS_HOST}/api/2.0/clusters/list" \
   //          --header "Authorization: Bearer ${DATABRICKS_TOKEN}" \
   // See https://docs.databricks.com/api/workspace/clusters/list
   public static native DatabricksClusterListResponseParams create() /*-{
      return {
         "clusters": [
            {
               "cluster_id": "1038-946720-hs83g7qk",
               "creator_user_name": "dev@posit.co",
               "spark_context_id": 8946203563019376193,
               "driver_healthy": true,
               "cluster_name": "Cluster 1",
               "spark_version": "13.2.x-cpu-ml-scala2.12",
               "spark_conf": {
                  "spark.databricks.cluster.profile": "singleNode",
                  "spark.master": "local[*, 4]",
                  "spark.databricks.service.server.enabled": "true"
               },
               "aws_attributes": {
                  "first_on_demand": 1,
                  "availability": "ON_DEMAND",
                  "zone_id": "auto",
                  "spot_bid_price_percent": 100,
                  "ebs_volume_count": 0
               },
               "node_type_id": "i3.xlarge",
               "driver_node_type_id": "i3.xlarge",
               "custom_tags": {
                  "ResourceClass": "SingleNode"
               },
               "autotermination_minutes": 30,
               "enable_elastic_disk": true,
               "disk_spec": {
                  "disk_count": 0
               },
               "cluster_source": "UI",
               "single_user_name": "dev@posit.co",
               "policy_id": "9S73H063hQ2N93G2",
               "enable_local_disk_encryption": false,
               "instance_source": {
                  "node_type_id": "i3.xlarge"
               },
               "driver_instance_source": {
                  "node_type_id": "i3.xlarge"
               },
               "data_security_mode": "SINGLE_USER",
               "runtime_engine": "STANDARD",
               "effective_spark_version": "13.2.x-cpu-ml-scala2.12",
               "state": "TERMINATED",
               "state_message": "Inactive cluster terminated (inactive for 30 minutes).",
               "start_time": 1690482906802,
               "terminated_time": 1692816565564,
               "last_state_loss_time": 1692804813144,
               "last_activity_time": 1692804754031,
               "last_restarted_time": 1692804813172,
               "num_workers": 0,
               "default_tags": {
                  "Vendor": "Databricks",
                  "Creator": "dev@posit.co",
                  "ClusterName": "Cluster 1",
                  "ClusterId": "1038-946720-hs83g7qk"
               },
               "termination_reason": {
                  "code": "INACTIVITY",
                  "type": "SUCCESS",
                  "parameters": {
                     "inactivity_duration_min": "30"
                  }
               },
               "init_scripts_safe_mode": false
            },
            {
               "cluster_id": "9273-946423-9b36ls0",
               "creator_user_name": "dev@posit.co",
               "spark_context_id": 4738735132839458735,
               "driver_healthy": true,
               "cluster_name": "Cluster 2",
               "spark_version": "13.2.x-cpu-ml-scala2.12",
               "spark_conf": {
                  "spark.databricks.cluster.profile": "singleNode",
                  "spark.master": "local[*, 4]",
                  "spark.databricks.service.server.enabled": "true"
               },
               "aws_attributes": {
                  "first_on_demand": 1,
                  "availability": "ON_DEMAND",
                  "zone_id": "auto",
                  "spot_bid_price_percent": 100,
                  "ebs_volume_count": 0
               },
               "node_type_id": "i3.xlarge",
               "driver_node_type_id": "i3.xlarge",
               "custom_tags": {
                  "ResourceClass": "SingleNode"
               },
               "autotermination_minutes": 30,
               "enable_elastic_disk": true,
               "disk_spec": {
                  "disk_count": 0
               },
               "cluster_source": "UI",
               "single_user_name": "dev@posit.co",
               "policy_id": "9S73H063hQ2N93G2",
               "enable_local_disk_encryption": false,
               "instance_source": {
                  "node_type_id": "i3.xlarge"
               },
               "driver_instance_source": {
                  "node_type_id": "i3.xlarge"
               },
               "data_security_mode": "SINGLE_USER",
               "runtime_engine": "STANDARD",
               "effective_spark_version": "13.2.x-cpu-ml-scala2.12",
               "state": "RUNNING",
               "state_message": "Cluster is running",
               "start_time": 1690487906802,
               "terminated_time": 1692806565564,
               "last_state_loss_time": 1692804813144,
               "last_activity_time": 1692804754031,
               "last_restarted_time": 1692804813172,
               "num_workers": 0,
               "default_tags": {
                  "Vendor": "Databricks",
                  "Creator": "dev@posit.co",
                  "ClusterName": "Cluster 2",
                  "ClusterId": "9273-946423-9b36ls0"
               },
               "termination_reason": {
                  "code": "INACTIVITY",
                  "type": "SUCCESS",
                  "parameters": {
                     "inactivity_duration_min": "30"
                  }
               },
               "init_scripts_safe_mode": false
            },
            {
               "cluster_id": "8536-253847-j38f71j2",
               "creator_user_name": "dev@posit.co",
               "spark_context_id": 9562394638294575739,
               "driver_healthy": true,
               "cluster_name": "Cluster 3",
               "spark_version": "13.2.x-cpu-ml-scala2.12",
               "spark_conf": {
                  "spark.databricks.cluster.profile": "singleNode",
                  "spark.master": "local[*, 4]",
                  "spark.databricks.service.server.enabled": "true"
               },
               "aws_attributes": {
                  "first_on_demand": 1,
                  "availability": "ON_DEMAND",
                  "zone_id": "auto",
                  "spot_bid_price_percent": 100,
                  "ebs_volume_count": 0
               },
               "node_type_id": "i3.xlarge",
               "driver_node_type_id": "i3.xlarge",
               "custom_tags": {
                  "ResourceClass": "SingleNode"
               },
               "autotermination_minutes": 30,
               "enable_elastic_disk": true,
               "disk_spec": {
                  "disk_count": 0
               },
               "cluster_source": "UI",
               "single_user_name": "dev@posit.co",
               "policy_id": "2S73JW7H9135296B",
               "enable_local_disk_encryption": false,
               "instance_source": {
                  "node_type_id": "i3.xlarge"
               },
               "driver_instance_source": {
                  "node_type_id": "i3.xlarge"
               },
               "data_security_mode": "SINGLE_USER",
               "runtime_engine": "STANDARD",
               "effective_spark_version": "13.2.x-cpu-ml-scala2.12",
               "state": "PENDING",
               "state_message": "Cluster is starting up",
               "start_time": 1690487901170,
               "terminated_time": 1692806563109,
               "last_state_loss_time": 1692804813144,
               "last_activity_time": 1692804754031,
               "last_restarted_time": 1692804813172,
               "num_workers": 0,
               "default_tags": {
                  "Vendor": "Databricks",
                  "Creator": "dev@posit.co",
                  "ClusterName": "Cluster 3",
                  "ClusterId": "8536-253847-j38f71j2"
               },
               "termination_reason": {
                  "code": "INACTIVITY",
                  "type": "SUCCESS",
                  "parameters": {
                     "inactivity_duration_min": "30"
                  }
               },
               "init_scripts_safe_mode": false
            }
         ]
      };
   }-*/;
}
