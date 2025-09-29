/*
 * server.go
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
package server

import (
	"fmt"
	"html"
	"log/slog"
	"net"
	"net/http"
	"os"
	"os/user"
	"path/filepath"
	"strconv"

	"github.com/julienschmidt/httprouter"
	"github.com/rstudio/rstudio-pro/src/go/admin_ui/api"
	"github.com/rstudio/rstudio-pro/src/go/admin_ui/flags"
)

// These variables are set by the build process in
// src/go/admin_ui/CMakeLists.txt
var (
	AdminUiPathPrefix   = ""
	ConfigApiPathPrefix = "/api"
	ConfigApiVersion    = "dev"
)

func addStatic(router *httprouter.Router) error {
	webroot, err := os.Executable()
	if err != nil {
		return err
	}

	webroot, err = filepath.EvalSymlinks(webroot)
	if err != nil {
		return err
	}

	webroot = filepath.Dir(webroot)
	wwwAdminUi := filepath.Join(filepath.Dir(webroot), "www-admin-ui")
	if _, err := os.Stat(wwwAdminUi); err == nil {
		webroot = filepath.Join(wwwAdminUi, AdminUiPathPrefix)
	} else {
		webroot = filepath.Join(webroot, "web", "dist")
	}
	slog.Debug("Serving static files from " + webroot)

	// If there's nothing registered for the URL, check to see if there's a static file.
	// Create a custom file server handler that falls back to index.html for SPA routing
	router.NotFound = http.StripPrefix(AdminUiPathPrefix, http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		// First try to serve the file directly
		path := filepath.Join(webroot, r.URL.Path)
		slog.Debug("Handling request path: " + r.URL.Path)
		_, err := os.Stat(path)
		if err == nil {
			http.FileServer(http.Dir(webroot)).ServeHTTP(w, r)
			return
		}

		// If file doesn't exist, serve index.html for client-side routing
		http.ServeFile(w, r, filepath.Join(webroot, "index.html"))
	}))

	slog.Debug("Admin UI path prefix: " + AdminUiPathPrefix)

	router.GET(fmt.Sprintf("%s/%s/whoami", ConfigApiPathPrefix, ConfigApiVersion), func(w http.ResponseWriter, r *http.Request, _ httprouter.Params) {
		// get username from X-RStudio-Admin-Username header
		username := r.Header.Get("X-RStudio-Admin-Username")
		// write username to response
		escapedUsername := html.EscapeString(username)
		fmt.Fprintf(w, "Hello %s!", escapedUsername)
	})

	return nil
}

func newRouter(base string, readOnlyMode bool) (*httprouter.Router, error) {
	router := httprouter.New()
	router.SaveMatchedRoutePath = true

	router.GET(base+"/schema", api.GetSchema())
	router.GET(base+"/values", api.GetValues())
	if !readOnlyMode {
		router.POST(base+"/values", api.SetValues())
		router.POST(base+"/validate", api.ValidateValues())
		router.POST(base+"/reload", api.ReloadConfig())
	}

	return router, nil
}

func Serve(readOnlyMode bool) error {
	router, err := newRouter(fmt.Sprintf("%s/%s", ConfigApiPathPrefix, ConfigApiVersion), readOnlyMode)
	if err != nil {
		return err
	}

	if !readOnlyMode {
		err = addStatic(router)
		if err != nil {
			return err
		}
	}

	if flags.DEV {
		slog.Debug("\x1b[33;1mRunning in DEV mode\x1b[0m")
		if testConfigDir := os.Getenv("RSTUDIO_CONFIG_DIR"); testConfigDir != "" {
			slog.Debug(fmt.Sprintf("\x1b[33;1mUsing test config dir: %s\x1b[0m", testConfigDir))
		}
	}

	socketPath := os.Getenv("WORKBENCH_ADMIN_SOCKET_PATH")
	serverUser := os.Getenv("WORKBENCH_SERVICE_USER")
	if socketPath != "" {
		_ = os.Remove(socketPath)
		slog.Debug("Listening on unix socket", "socketPath", socketPath)
		l, err := net.Listen("unix", socketPath)
		if err != nil {
			return err
		}
		// make sure the socket is read/writable by the server user
		if serverUser == "" {
			return fmt.Errorf("WORKBENCH_SERVICE_USER is not set")
		}
		user, err := user.Lookup(serverUser)
		if err != nil {
			return err
		}
		uid, err := strconv.Atoi(user.Uid)
		if err != nil {
			return err
		}
		gid, err := strconv.Atoi(user.Gid)
		if err != nil {
			return err
		}
		err = os.Chown(socketPath, uid, gid)
		if err != nil {
			return err
		}
		err = os.Chmod(socketPath, 0660)
		if err != nil {
			return err
		}
		defer os.Remove(socketPath)
		defer l.Close()
		return http.Serve(l, router)
	} else {
		addr := "localhost:3031"
		slog.Debug("Admin service started", "address", addr)
		return http.ListenAndServe(addr, router)
	}
}
