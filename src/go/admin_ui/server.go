package main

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
		webroot = wwwAdminUi
	} else {
		webroot = filepath.Join(webroot, "web", "dist")
	}
	slog.Debug("Serving static files from " + webroot)

	// If there's nothing registered for the URL, check to see if there's a static file.
	router.NotFound = http.FileServer(http.Dir(webroot))

	router.GET("/api/config/v1/whoami", func(w http.ResponseWriter, r *http.Request, params httprouter.Params) {
		// get username from X-RStudio-Admin-Username header
		username := r.Header.Get("X-RStudio-Admin-Username")
		// write username to response
		escapedUsername := html.EscapeString(username)
		fmt.Fprintf(w, "Hello %s!", escapedUsername)
	})

	return nil
}

func newRouter(base string) (*httprouter.Router, error) {
	router := httprouter.New()
	router.SaveMatchedRoutePath = true

	router.GET(base+"/schema", api.GetSchema)
	router.GET(base+"/values", api.GetValues)
	router.POST(base+"/values", api.SetValues)
	router.POST(base+"/validate", api.ValidateValues)
	router.POST(base+"/reload", api.ReloadConfig)

	return router, nil
}

func Serve() error {
	router, err := newRouter("/api/config/v1")
	if err != nil {
		return err
	}

	err = addStatic(router)
	if err != nil {
		return err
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
