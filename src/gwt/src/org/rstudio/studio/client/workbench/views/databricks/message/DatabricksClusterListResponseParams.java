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
            "cluster_id": "0816-202456-xfnbzrvi",
            "creator_user_name": "admin@posit.co",
            "driver": {
              "private_ip": "10.52.248.167",
              "node_id": "f6c8591f7df540b1a990f570b29cf8c0",
              "instance_id": "i-0d6a6b13d555f699a",
              "start_timestamp": 1692217719469,
              "node_aws_attributes": {
                "is_spot": false
              },
              "node_attributes": {
                "is_spot": false
              },
              "host_private_ip": "10.52.226.38"
            },
            "executors": [
              {
                "private_ip": "10.52.231.57",
                "node_id": "13b8a1888ca248cea2c6821c0a1f0737",
                "instance_id": "i-066d71a02479d0d0e",
                "start_timestamp": 1692217719432,
                "node_aws_attributes": {
                  "is_spot": true
                },
                "node_attributes": {
                  "is_spot": true
                },
                "host_private_ip": "10.52.242.129"
              }
            ],
            "spark_context_id": 8447697721404797000,
            "driver_healthy": true,
            "jdbc_port": 10000,
            "cluster_name": "Example Power User Compute Cluster",
            "spark_version": "13.2.x-cpu-ml-scala2.12",
            "aws_attributes": {
              "first_on_demand": 1,
              "availability": "SPOT_WITH_FALLBACK",
              "zone_id": "auto",
              "spot_bid_price_percent": 100
            },
            "node_type_id": "m5d.large",
            "driver_node_type_id": "m5d.large",
            "autotermination_minutes": 120,
            "enable_elastic_disk": true,
            "disk_spec": {},
            "cluster_source": "UI",
            "single_user_name": "admin@posit.co",
            "policy_id": "9A644F43BC000697",
            "enable_local_disk_encryption": false,
            "instance_source": {
              "node_type_id": "m5d.large"
            },
            "driver_instance_source": {
              "node_type_id": "m5d.large"
            },
            "data_security_mode": "SINGLE_USER",
            "runtime_engine": "STANDARD",
            "effective_spark_version": "13.2.x-cpu-ml-scala2.12",
            "state": "RUNNING",
            "state_message": "",
            "start_time": 1692217496582,
            "last_state_loss_time": 0,
            "last_activity_time": 1692217790712,
            "last_restarted_time": 1692217886037,
            "autoscale": {
              "min_workers": 1,
              "max_workers": 2,
              "target_workers": 1
            },
            "cluster_memory_mb": 16384,
            "cluster_cores": 4,
            "default_tags": {
              "Vendor": "Databricks",
              "Creator": "admin@posit.co",
              "ClusterName": "Example Power User Compute Cluster",
              "ClusterId": "0816-202456-xfnbzrvi"
            },
            "init_scripts_safe_mode": false
          },
          {
            "cluster_id": "0816-195313-q7pdgtro",
            "creator_user_name": "admin@posit.co",
            "driver": {
              "private_ip": "10.52.187.189",
              "node_id": "97acb34e7b4f4272a36661052f54bdc1",
              "instance_id": "i-06ca198b3753d38bc",
              "start_timestamp": 1692215869740,
              "node_aws_attributes": {
                "is_spot": false
              },
              "node_attributes": {
                "is_spot": false
              },
              "host_private_ip": "10.52.171.70"
            },
            "executors": [
              {
                "private_ip": "10.52.191.40",
                "node_id": "86df6f59095d4c2f9bca2118078085bc",
                "instance_id": "i-0e4a7c932275a6318",
                "start_timestamp": 1692215869769,
                "node_aws_attributes": {
                  "is_spot": true
                },
                "node_attributes": {
                  "is_spot": true
                },
                "host_private_ip": "10.52.191.204"
              },
              {
                "private_ip": "10.52.191.169",
                "node_id": "8074c050e41143bc8cc0d329a0734a4e",
                "instance_id": "i-0e72935487e5c88e8",
                "start_timestamp": 1692215869796,
                "node_aws_attributes": {
                  "is_spot": false
                },
                "node_attributes": {
                  "is_spot": false
                },
                "host_private_ip": "10.52.189.13"
              }
            ],
            "spark_context_id": 5565595047800877000,
            "driver_healthy": true,
            "jdbc_port": 10000,
            "cluster_name": "Shared Compute Cluster",
            "spark_version": "13.2.x-scala2.12",
            "aws_attributes": {
              "first_on_demand": 2,
              "availability": "SPOT_WITH_FALLBACK",
              "zone_id": "auto",
              "spot_bid_price_percent": 100,
              "ebs_volume_type": "GENERAL_PURPOSE_SSD",
              "ebs_volume_count": 1,
              "ebs_volume_size": 100
            },
            "node_type_id": "m4.large",
            "driver_node_type_id": "m4.large",
            "autotermination_minutes": 0,
            "enable_elastic_disk": true,
            "disk_spec": {
              "disk_type": {
                "ebs_volume_type": "GENERAL_PURPOSE_SSD"
              },
              "disk_count": 1,
              "disk_size": 100
            },
            "cluster_source": "UI",
            "policy_id": "9A644F43BC000698",
            "enable_local_disk_encryption": false,
            "instance_source": {
              "node_type_id": "m4.large"
            },
            "driver_instance_source": {
              "node_type_id": "m4.large"
            },
            "data_security_mode": "USER_ISOLATION",
            "runtime_engine": "STANDARD",
            "effective_spark_version": "13.2.x-scala2.12",
            "state": "RUNNING",
            "state_message": "",
            "start_time": 1692215593711,
            "last_state_loss_time": 0,
            "last_activity_time": 1692215987647,
            "last_restarted_time": 1692216119142,
            "autoscale": {
              "min_workers": 2,
              "max_workers": 10,
              "target_workers": 2
            },
            "cluster_memory_mb": 24576,
            "cluster_cores": 6,
            "default_tags": {
              "Vendor": "Databricks",
              "Creator": "admin@posit.co",
              "ClusterName": "Shared Compute Cluster",
              "ClusterId": "0816-195313-q7pdgtro"
            },
            "init_scripts_safe_mode": false
          },
          {
            "cluster_id": "0724-170606-xoli5rxf",
            "creator_user_name": "user@posit.co",
            "spark_context_id": 1462331952290290700,
            "driver_healthy": true,
            "cluster_name": "Test Cluster",
            "spark_version": "13.2.x-cpu-ml-scala2.12",
            "spark_conf": {
              "spark.databricks.cluster.profile": "singleNode",
              "spark.master": "local[*, 4]"
            },
            "aws_attributes": {
              "first_on_demand": 1,
              "availability": "ON_DEMAND",
              "zone_id": "auto",
              "spot_bid_price_percent": 100
            },
            "node_type_id": "i3.xlarge",
            "driver_node_type_id": "i3.xlarge",
            "custom_tags": {
              "ResourceClass": "SingleNode"
            },
            "autotermination_minutes": 4320,
            "enable_elastic_disk": true,
            "disk_spec": {},
            "cluster_source": "UI",
            "single_user_name": "user@posit.co",
            "policy_id": "9A644F43BC000696",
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
            "state_message": "Inactive cluster terminated (inactive for 4320 minutes).",
            "start_time": 1690218366321,
            "terminated_time": 1690477815189,
            "last_state_loss_time": 0,
            "last_activity_time": 1690218601508,
            "last_restarted_time": 1690218658741,
            "num_workers": 0,
            "default_tags": {
              "Vendor": "Databricks",
              "Creator": "user@posit.co",
              "ClusterName": "Test Cluster",
              "ClusterId": "0724-170606-xoli5rxf"
            },
            "termination_reason": {
              "code": "INACTIVITY",
              "type": "SUCCESS",
              "parameters": {
                "inactivity_duration_min": "4320"
              }
            },
            "init_scripts_safe_mode": false
          },
          {
            "cluster_id": "0731-212245-8d63eyre",
            "creator_user_name": "user@posit.co",
            "spark_context_id": 6842293702132809000,
            "driver_healthy": true,
            "cluster_name": "Personal Compute Cluster",
            "spark_version": "13.2.x-cpu-ml-scala2.12",
            "spark_conf": {
              "spark.databricks.cluster.profile": "singleNode",
              "spark.master": "local[*, 4]"
            },
            "aws_attributes": {
              "first_on_demand": 1,
              "availability": "ON_DEMAND",
              "zone_id": "auto",
              "spot_bid_price_percent": 100
            },
            "node_type_id": "i3.xlarge",
            "driver_node_type_id": "i3.xlarge",
            "custom_tags": {
              "ResourceClass": "SingleNode",
              "custom": "value"
            },
            "autotermination_minutes": 4320,
            "enable_elastic_disk": true,
            "disk_spec": {},
            "cluster_source": "UI",
            "single_user_name": "user@posit.co",
            "policy_id": "9A644F43BC000696",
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
            "state_message": "Inactive cluster terminated (inactive for 4320 minutes).",
            "start_time": 1690838566021,
            "terminated_time": 1691098036038,
            "last_state_loss_time": 0,
            "last_activity_time": 1690838800710,
            "last_restarted_time": 1690838857528,
            "num_workers": 0,
            "default_tags": {
              "Vendor": "Databricks",
              "Creator": "user@posit.co",
              "ClusterName": "Personal Compute Cluster",
              "ClusterId": "0731-212245-8d63eyre"
            },
            "termination_reason": {
              "code": "INACTIVITY",
              "type": "SUCCESS",
              "parameters": {
                "inactivity_duration_min": "4320"
              }
            },
            "init_scripts_safe_mode": false
          }
        ]
      };
   }-*/;
}
