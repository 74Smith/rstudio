/*
 * delete.go
 *
 * Copyright (C) 2025 by Posit Software, PBC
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

package cmd

import (
	"context"
	"errors"
	"fmt"

	"github.com/urfave/cli/v3"
)

// newDeleteCommand creates a new command for deleting runtimes
func newDeleteCommand() *cli.Command {
	var (
		runtimeID         string
		clusterName       string
		clusterResourceID string
	)

	return &cli.Command{
		Name:  "delete",
		Usage: "Delete runtime environments",
		Description: `Delete runtime environments by ID or cluster information.
When deleting by cluster name without specifying resource ID, all runtimes
for that cluster will be deleted regardless of their resource ID.

Examples:
  # Delete by runtime ID
  sudo rstudio-server runtimes delete --id=8f7e6d5c-4b3a-2d1c-9f8e-7d6c5b4a3f2e

  # Delete by cluster name (deletes ALL runtimes for this cluster)
  sudo rstudio-server runtimes delete --cluster-name=test-cluster

  # Delete by cluster name and specific resource ID
  sudo rstudio-server runtimes delete --cluster-name=test-cluster --resource-id=test-resource
`,
		Flags: []cli.Flag{
			&cli.StringFlag{
				Name:        "id",
				Usage:       "Delete runtime by ID",
				Destination: &runtimeID,
			},
			&cli.StringFlag{
				Name:        "cluster-name",
				Aliases:     []string{"n"},
				Usage:       "Delete runtimes by cluster name",
				Destination: &clusterName,
			},
			&cli.StringFlag{
				Name:        "resource-id",
				Aliases:     []string{"r"},
				Usage:       "Delete runtimes by resource ID (optional). If omitted when used with --cluster-name, deletes all runtimes for the cluster regardless of resource ID.",
				Destination: &clusterResourceID,
			},
		},
		Action: func(ctx context.Context, cmd *cli.Command) error {
			client := getClient()

			if runtimeID != "" {
				client.Logger.Info("Deleting runtime by ID", "id", runtimeID)
				result, err := client.DeleteRuntimeByID(runtimeID)
				if err != nil {
					client.Logger.Error("Failed to delete runtime by ID", "id", runtimeID, "error", err)
					return err
				}

				client.Logger.Info("Successfully deleted runtime", "id", runtimeID)
				fmt.Println(string(result))
				return nil
			}

			if clusterName != "" {
				client.Logger.Info("Deleting runtimes by cluster information",
					"cluster_name", clusterName, "resource_id", clusterResourceID)

				result, err := client.DeleteRuntimesByResource(clusterName, clusterResourceID)
				if err != nil {
					client.Logger.Error("Failed to delete runtimes by resource",
						"cluster_name", clusterName, "resource_id", clusterResourceID, "error", err)
					return err
				}

				client.Logger.Info("Successfully deleted runtimes by resource",
					"cluster_name", clusterName, "resource_id", clusterResourceID)
				fmt.Println(string(result))

				return nil
			}

			return errors.New("must specify either --id or --cluster-name")
		},
	}
}
