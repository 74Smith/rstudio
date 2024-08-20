/*
 * serve.go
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

package cmd

import (
	"log/slog"
	"net"
	"net/http"
	"os"

	"github.com/spf13/cobra"

	"github.com/rstudio/rstudio-pro/src/go/user_service/api"
	"github.com/rstudio/rstudio-pro/src/go/user_service/store"
)

func NewServeCommand(o *store.DBOptions) *cobra.Command {
	return &cobra.Command{
		Use:   "serve",
		Short: "Start the SCIM v2 API server",
		RunE:  runServe(o),
	}
}

func runServe(o *store.DBOptions) func(*cobra.Command, []string) error {
	return func(cmd *cobra.Command, args []string) error {
		db, err := store.NewUserDB(o)
		if err != nil {
			return err
		}
		cfg := api.NewConfig()
		cfg.WithAuthSchemes(api.OAuthBearerAuthScheme)
		router, err := api.NewRouterWithConfig(db, cfg)
		if err != nil {
			return err
		}
		socketPath := os.Getenv("WORKBENCH_USER_SERVICE_SOCKET_PATH")
		if socketPath != "" {
			_ = os.Remove(socketPath)
			slog.Info("Starting user service", "socket", socketPath)
			l, err := net.Listen("unix", socketPath)
			if err != nil {
				return err
			}
			// Make sure other processes can access the socket
			if err := os.Chmod(socketPath, 0666); err != nil {
				return err
			}
			defer os.Remove(socketPath)
			defer l.Close()
			return http.Serve(l, router)
		} else {
			slog.Info("Starting user service", "address", ":23579")
			return http.ListenAndServe(":23579", router)
		}
	}
}
