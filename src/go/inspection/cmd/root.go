package cmd

import (
	"context"
	"fmt"
	"os"

	"github.com/rstudio/rstudio-pro/src/go/inspector/pkg/config"
	"github.com/rstudio/rstudio-pro/src/go/inspector/pkg/discovery"
	"github.com/spf13/cobra"
)

// Config holds all CLI configuration
var cfg *config.Config

// rootCmd represents the base command that directly discovers environments
var rootCmd = &cobra.Command{
	Use:   "inspector",
	Short: "Environment Inspection Tool",
	Long: `Environment Inspection Tool for discovering and inspecting
development environments in your system using appropriate language-specific tools.
`,
	RunE: runDiscover,
}

// Execute adds all child commands to the root command and sets flags appropriately.
func Execute() {
	if err := rootCmd.Execute(); err != nil {
		fmt.Println(err)
		os.Exit(1)
	}
}

// runDiscover is the main function that discovers and displays environments
func runDiscover(cmd *cobra.Command, args []string) error {
	ctx := context.Background()
	ctx = config.WithConfig(ctx, cfg)

	environments, err := discovery.DiscoverEnvironment(ctx)
	if err != nil {
		return fmt.Errorf("failed to discover environments: %w", err)
	}

	json, err := environments.ToJSON()
	if err != nil {
		return fmt.Errorf("failed to convert environments to JSON: %w", err)
	}
	fmt.Println(json)
	return nil
}

func init() {
	cfg = config.Default()

	rootCmd.Flags().IntVarP(&cfg.Verbose, "verbose", "v", 0, "Verbosity level (0=warnings, 1=info, 2=debug, 3+=trace)")
	rootCmd.Flags().StringSliceVarP(&cfg.Languages, "languages", "l", cfg.Languages, "Languages to inspect (python, r). Defaults to all languages")
	rootCmd.Flags().StringSliceVarP(&cfg.PythonPaths, "python-paths", "p", []string{}, "Paths to search for python environments")
	rootCmd.Flags().StringSliceVarP(&cfg.RPaths, "r-paths", "r", []string{}, "Paths to search for R environments")
	rootCmd.Flags().IntVar(&cfg.MaxSymlinkDepth, "max-symlink-depth", cfg.MaxSymlinkDepth, "Maximum depth to follow symbolic links (0 to disable symlink following)")

	// Python Environment Tools configuration
	rootCmd.Flags().StringVar(&cfg.PetExecutablePath, "pet-path", cfg.PetExecutablePath, "Path to the Python Environment Tools executable")
	rootCmd.Flags().IntVar(&cfg.CommandTimeout, "timeout", cfg.CommandTimeout, "Timeout for external commands in seconds")
}
