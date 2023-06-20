// Copyright 2022 RStudio, PBC

package cmd

import (
	"log"
	"net/http"

	"github.com/rstudio/rstudio-pro/src/go/user_service/api"
	"github.com/spf13/cobra"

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
		log.Printf("INFO msg=listening addr=%s", ":23579")
		return http.ListenAndServe(":23579", router)
	}
}
