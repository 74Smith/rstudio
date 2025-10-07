package cmd

import (
	"context"
	"os"
	"time"

	"github.com/urfave/cli/v3"
)

const (
	// Default number of days of log history to gather
	defaultLogFileDays = 7
	// Default output directory
	defaultOutputDir = "/tmp/rstudio-diagnostics"
)

// NewRootCommand creates the root command for the diagnostics CLI
func NewRootCommand(version, buildDate string) *cli.Command {
	return &cli.Command{
		Name:    "diagnostics",
		Usage:   "RStudio Pro diagnostics tool",
		Version: version + " (built: " + buildDate + ")",
		Commands: []*cli.Command{
			newRunCommand(),
		},
		Flags: []cli.Flag{
			&cli.IntFlag{
				Name:    "days",
				Aliases: []string{"d"},
				Usage:   "Number of days of log history to gather",
				Value:   defaultLogFileDays,
			},
			&cli.StringFlag{
				Name:    "user",
				Aliases: []string{"u"},
				Usage:   "Collect logs for a specific user",
			},
			&cli.StringFlag{
				Name:    "output-location",
				Aliases: []string{"o"},
				Usage:   "An optional location where the diagnostics report should be written",
				Value: func() string {
					date := time.Now().Format("060102150405")
					hostname, err := getHostname()
					if err != nil {
						hostname = "unknown"
					}
					return defaultOutputDir + "/" + hostname + "-" + date
				}(),
			},
			&cli.BoolFlag{
				Name:  "verbose",
				Usage: "Enable verbose output",
				Value: false,
			},
		},
		// If no command is specified, run the diagnostics
		Action: func(ctx context.Context, cmd *cli.Command) error {
			// Call the run command's Action function
			return newRunCommand().Action(ctx, cmd)
		},
	}
}

// getHostname returns the system hostname or an error
func getHostname() (string, error) {
	return os.Hostname()
}
