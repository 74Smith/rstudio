/*
 * main.go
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

package main

import (
	"log/slog"
	"net/http"
	"net/http/pprof"
	"os"
	"path"

	"github.com/rstudio/rstudio-pro/src/go/slogger"
	"github.com/rstudio/rstudio-pro/src/go/user_service/cmd"
)

func main() {
	lgr := slogger.New(path.Base(os.Args[0]), os.Stdout, slog.LevelDebug)
	slog.SetDefault(lgr)

	if os.Getenv("USER_SERVICE_ENABLE_PROFILING") != "" {
		lgr.Info("Profiling enabled")
		mux := http.NewServeMux()

		mux.HandleFunc("/debug/pprof/", pprof.Index)
		mux.HandleFunc("/debug/pprof/cmdline", pprof.Cmdline)
		mux.HandleFunc("/debug/pprof/profile", pprof.Profile)
		mux.HandleFunc("/debug/pprof/symbol", pprof.Symbol)
		mux.HandleFunc("/debug/pprof/trace", pprof.Trace)

		server := &http.Server{
			Addr:    ":6060",
			Handler: mux,
		}

		go func() {
			if err := server.ListenAndServe(); err != nil {
				lgr.Error("Error start profiling server",
					"error", err)
			}
		}()
	}

	if os.Getenv("WORKBENCH_MKHOMEDIR") == "1" {
		if err := raisePrivileges(lgr); err != nil {
			lgr.Error("Error raising privileges", "error", err)
			os.Unsetenv("WORKBENCH_MKHOMEDIR")
		}
	}

	if err := cmd.NewRootCommand().Execute(); err != nil {
		os.Exit(1)
	}
}
