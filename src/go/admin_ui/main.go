/*
 * main.go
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
package main

import (
	"flag"
	"log/slog"
	"os"
	"path"

	"github.com/rstudio/rstudio-pro/src/go/admin_ui/launcherclient"
	"github.com/rstudio/rstudio-pro/src/go/admin_ui/schema"
	"github.com/rstudio/rstudio-pro/src/go/admin_ui/server"
	"github.com/rstudio/rstudio-pro/src/go/slogger"
)

func main() {
	checkPtr := flag.Bool("check", false, "exit after validating schema")
	flag.Parse()

	lgr := slogger.New(path.Base(os.Args[0]), os.Stdout, slog.LevelDebug)
	slog.SetDefault(lgr)

	// Construct the schema on startup to validate and cache it.
	// If the schema has errors, this will panic.
	_ = schema.GetConfigSchema()
	// Make sure the launcher key can be constructed on startup.
	// If there are errors, this will panic.
	launcherclient.InitLauncherKey()

	if *checkPtr {
		slog.Info("Configuration check OK")
		os.Exit(0)
	}

	err := server.Serve()
	if err != nil {
		slog.Error("Admin service failed", "error", err)
		os.Exit(1)
	}
}
