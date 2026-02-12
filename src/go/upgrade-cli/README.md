# upgrade-cli

A command-line tool for upgrading Workbench components.

## Overview

The `upgrade-cli` tool provides a standardized way to upgrade components of Workbench. It is designed to be invoked through the `rstudio-server` admin CLI as:

```bash
sudo rstudio-server upgrade [component] [options]
```

## Current Status

This is a skeleton implementation with stub functionality. The CLI structure, command routing, and argument parsing are in place, but the core upgrade logic has not been implemented.

## Architecture

- **main.go**: Entry point with root permission checks
- **cmd/root.go**: Root command definition with global flags and logging setup
- **cmd/positron.go**: Positron upgrade subcommand with stub implementation

## Usage

### Positron Upgrade

Upgrade Positron to a specific version or the latest compatible version:

```bash
# Upgrade to the latest compatible version
sudo rstudio-server upgrade positron

# Upgrade to a specific version
sudo rstudio-server upgrade positron --version 2026.02.0-109

# Upgrade from a local archive file
sudo rstudio-server upgrade positron --file /path/to/positron.tar.gz

# Check if an upgrade is available without upgrading
sudo rstudio-server upgrade positron --check
```

### Global Flags

- `--verbose, -v`: Verbosity level (0-2)
  - 0: Errors only
  - 1: Info (default)
  - 2: Debug

### Positron Command Flags

- `--version`: Specific version to install (e.g., 2026.02.0-109)
- `--file, -f`: Path to a local Positron archive file
- `--check`: Check if an upgrade is available without upgrading
- `--help, -h`: Show help information

## Development

### Building

The tool is built as part of the CMake build system for Workbench. To build just the `upgrade-cli` binary:

```bash
# Build the upgrade-cli binary
cmake --build /build --config Debug --target upgrade
```

### Testing Locally

You can test the binary directly:

```bash
# From the build directory
sudo /build/src/go/upgrade-cli/upgrade-cli positron --check

# After installation
sudo /usr/lib/rstudio-server/bin/upgrade-cli positron --help
```

## Integration with rstudio-server

This tool is designed to be integrated into the `rstudio-server` admin CLI. The integration will add an `upgrade` subcommand that delegates to this binary.

## Future Extensions

The generic naming (`upgrade-cli`) allows for additional upgrade subcommands to be added in the future for other Workbench components.

## Dependencies

- Go 1.21+
- [urfave/cli/v3](https://github.com/urfave/cli) - CLI framework
- Internal `slogger` package - Structured logging
