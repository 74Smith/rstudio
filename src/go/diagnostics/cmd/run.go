package cmd

import (
	"context"
	"fmt"
	"os"
	"path/filepath"

	"github.com/urfave/cli/v3"
)

// newRunCommand creates the run command for the diagnostics CLI
func newRunCommand() *cli.Command {
	return &cli.Command{
		Name:    "run",
		Aliases: []string{"run-diagnostics"},
		Usage:   "Run diagnostics and generate a report",
		Description: `Collects system information, configuration, and logs to help diagnose issues
with the RStudio Pro deployment. The report is saved to the specified output file.`,
		Action: func(ctx context.Context, cmd *cli.Command) error {
			// Get flag values from parent command if not provided directly
			outputFile := cmd.String("output-file")

			// Ensure parent directory exists for output file
			if err := ensureParentDir(outputFile); err != nil {
				return fmt.Errorf("failed to create output directory: %w", err)
			}

			// Check if running as root and print a warning if not
			if os.Geteuid() != 0 {
				fmt.Fprintln(os.Stderr, "Error: diagnostics should be run as the root user for complete information.")
				return nil
			}

			// Print startup message
			fmt.Printf("Generating diagnostics report in %s ...\n\n", outputFile)

			// TODO: add code that outputs the diagnostics report to the specified file

			return nil
		},
	}
}

// ensureParentDir ensures the parent directory exists for the given file path
func ensureParentDir(filePath string) error {
	dir := filepath.Dir(filePath)
	return os.MkdirAll(dir, 0755)
}
