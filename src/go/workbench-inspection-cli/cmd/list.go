/*
 * list.go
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
	"fmt"

	"github.com/urfave/cli/v3"
)

// newListCommand creates a new command for listing runtimes
func newListCommand() *cli.Command {
	var (
		clusterName string
		resourceID  string
	)

	return &cli.Command{
		Name:  "list",
		Usage: "List runtime environments",
		Description: `List available runtime environments with optional filtering by cluster name and/or resource ID.
If resource ID is not provided when filtering, all runtimes matching the cluster name
will be returned, regardless of their resource ID.

Examples:
  # List all runtimes
  sudo rstudio-server runtimes list

  # Filter by cluster name only (returns all runtimes for that cluster)
  sudo rstudio-server runtimes list --cluster-name=test-cluster

  # Filter by cluster name and specific resource ID
  sudo rstudio-server runtimes list --cluster-name=test-cluster --resource-id=test-resource`,
		Flags: []cli.Flag{
			&cli.StringFlag{
				Name:        "cluster-name",
				Aliases:     []string{"n"},
				Usage:       "Filter by cluster name",
				Destination: &clusterName,
			},
			&cli.StringFlag{
				Name:        "resource-id",
				Aliases:     []string{"r"},
				Usage:       "Filter by resource ID (optional). If omitted when used with --cluster-name, matches all runtimes for the cluster regardless of resource ID.",
				Destination: &resourceID,
			},
		},
		Action: func(ctx context.Context, cmd *cli.Command) error {
			client := getClient()
			result, err := client.ListRuntimes(clusterName, resourceID)
			if err != nil {
				client.Logger.Error("Error listing runtimes", "error", err)
				return err
			}

			client.Logger.Info("Got runtime list result")

			fmt.Println(string(result))

			return nil
		},
	}
}
