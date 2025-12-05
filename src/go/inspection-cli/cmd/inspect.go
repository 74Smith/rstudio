/*
 * add.go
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

// newInspectCommand creates a new command for inspecting interpreters
func newInspectCommand() *cli.Command {
	var cluster string
	var image string
	var queue string
	var pythonPaths []string
	var rPaths []string
	var languages []string
	var user string

	return &cli.Command{
		Name:  "inspect",
		Usage: "(preview) Inspect interpreter environments",
		Description: `Inspect available interpreter environments in the cluster and resource specified.

Examples:
  # Inspect all interpreters in a cluster
  sudo rstudio-server interpreters inspect --cluster=Local --user=a-workbench-user

  # Inspect image in a cluster
  sudo rstudio-server interpreters inspect --cluster=Kubernetes --image=rstudio/workbench-session:ubuntu2204-r4.4.3_4.3.3-py3.11.13_3.10.18 --user=a-workbench-user
  
  # Inspect queue in a cluster
  sudo rstudio-server interpreters inspect --cluster=Slurm --queue=high-mem --user=a-workbench-user

  # Inspect only Python interpreters
  sudo rstudio-server interpreters inspect --cluster=Local --language=python --user=a-workbench-user

  # Inspect only R interpreters
  sudo rstudio-server interpreters inspect --cluster=Local --language=r --user=a-workbench-user`,
		Flags: []cli.Flag{
			&cli.StringFlag{
				Name:        "cluster",
				Aliases:     []string{"n"},
				Usage:       "Inspect interpreter by cluster name",
				Destination: &cluster,
			},
			&cli.StringFlag{
				Name:  "user",
				Aliases: []string{"u"},
				Usage: "User to inspect interpreters as. Required.",
				Destination: &user,
			},
			&cli.StringFlag{
				Name:        "image",
				Aliases:     []string{"i"},
				Usage:       "Inspect interpreters in this cluster using this image.",
				Destination: &image,
			},
			&cli.StringFlag{
				Name:        "queue",
				Aliases:     []string{"q"},
				Usage:       "Inspect interpreters in this cluster using this queue.",
				Destination: &queue,
			},
			&cli.StringSliceFlag{
				Name:        "python-path",
				Aliases:     []string{"p"},
				Usage:       "Specify additional Python paths to include.",
				Destination: &pythonPaths,
			},
			&cli.StringSliceFlag{
				Name:        "r-path",
				Aliases:     []string{"r"},
				Usage:       "Specify additional R paths to include.",
				Destination: &rPaths,
			},
			&cli.StringSliceFlag{
				Name:        "language",
				Aliases:     []string{"l"},
				Usage:       "Specify languages to inspect (python, r). Defaults to all languages.",
				Destination: &languages,
			},
		},
		Action: func(ctx context.Context, cmd *cli.Command) error {
			client := getClient()
			result, err := client.Inspect(cluster, image, queue, pythonPaths, rPaths, languages, user)
			if err != nil {
				client.Logger.Error("Error listing interpreters", "error", err)
				return err
			}

			client.Logger.Info("Got interpreter inspection result")
			fmt.Println(string(result))

			return nil
		},
	}
}
