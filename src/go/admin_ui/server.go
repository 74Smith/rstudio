package main

import (
	"log"
	"log/slog"
	"net/http"
	"os"
	"path"

	"github.com/rstudio/rstudio-pro/src/go/slogger"
)

func static() {
	// index.html is in there, so this works as intended
	http.Handle("/", http.FileServer(http.Dir("web/dist")))
}

func Serve() {
	lgr := slogger.New(path.Base(os.Args[0]), os.Stdout, slog.LevelDebug)
	slog.SetDefault(lgr)
	static()
	addr := "0.0.0.0:3031"
	slog.Debug("Admin service started", "address", addr)
	log.Fatal(http.ListenAndServe(addr, nil))
}
