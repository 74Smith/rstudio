package main

import (
	"log/slog"
	"os"
	"path"

	"github.com/rstudio/rstudio-pro/src/go/slogger"
)

func main() {
	lgr := slogger.New(path.Base(os.Args[0]), os.Stdout, slog.LevelDebug)
	slog.SetDefault(lgr)
	err := Serve()
	if err != nil {
		slog.Error("Admin service failed", "error", err)
		os.Exit(1)
	}
}
