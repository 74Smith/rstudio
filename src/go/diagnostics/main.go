package main

import (
	"context"
	"log/slog"
	"os"

	"github.com/rstudio/rstudio-pro/src/go/diagnostics/cmd"
)

var (
	// Version is the application version - will be set during build
	Version = "dev"
	// BuildDate is the application build date - will be set during build
	BuildDate = "unknown"
)

func main() {
	// Initialize logger
	logger := slog.New(slog.NewTextHandler(os.Stdout, &slog.HandlerOptions{
		Level: slog.LevelDebug,
	}))
	slog.SetDefault(logger)

	// Create the CLI app with root command
	app := cmd.NewRootCommand(Version, BuildDate)

	// Run the app
	if err := app.Run(context.Background(), os.Args); err != nil {
		slog.Error("Application failed", "error", err)
		os.Exit(1)
	}
}
