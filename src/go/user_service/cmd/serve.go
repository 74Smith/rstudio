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
	"github.com/rstudio/rstudio-pro/src/go/common"
)

func NewServeCommand(o *common.DBOptions) *cobra.Command {
	return &cobra.Command{
		Use:   "serve",
		Short: "Start the SCIM v2 API server",
		RunE:  runServe(o),
	}
}

func runServe(o *common.DBOptions) func(*cobra.Command, []string) error {
	return func(cmd *cobra.Command, args []string) error {
		db, err := store.NewUserDB(o)
		if err != nil {
			return err
		}
		cfg := api.NewConfig()
		cfg.WithAuthSchemes(api.OAuthBearerAuthScheme)

		trustedRequestKey := os.Getenv("WORKBENCH_USER_SERVICE_REQUEST_KEY")
		if trustedRequestKey != "" {
			cfg.WithToken(trustedRequestKey, api.TokenScope{IsReadOnly: false, HasRootAccess: true})
		} else {
			slog.Warn("Workbench request key is not set, Workbench will not be able to proxy requests to this service")
		}
		nssRootToken := os.Getenv("WORKBENCH_USER_SERVICE_NSS_ROOT_TOKEN")
		if nssRootToken != "" {
			cfg.WithToken(nssRootToken, api.TokenScope{IsReadOnly: true, HasRootAccess: true})
		} else {
			slog.Warn("Workbench root NSS token is not set, root-level NSS operations will not be available")
		}
		nssUserToken := os.Getenv("WORKBENCH_USER_SERVICE_NSS_USER_TOKEN")
		if nssUserToken != "" {
			cfg.WithToken(nssUserToken, api.TokenScope{IsReadOnly: true, HasRootAccess: false})
		} else {
			slog.Warn("Workbench user NSS token is not set, user-level NSS operations will not be available")
		}
		cfg.WithRootAttributes(store.UserExtURI + ":shadowPassword")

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
