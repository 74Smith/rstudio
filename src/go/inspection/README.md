# Inspection

This is a small library which is used to inspect runtime environments in clusters. It's intended to be run by an inspection job and will report python + R runtimes that exist in the environment.

## CLI Options

| Option | Description | Default |
|--------|-------------|---------|
| `--verbose`, `-v` | Verbosity level (0=warnings, 1=info, 2=debug, 3+=trace) | 0 |
| `--python-paths`, `-p` | Paths to search for Python environments | [] |
| `--r-paths`, `-r` | Paths to search for R environments | [] |
| `--max-symlink-depth` | Maximum depth to follow symbolic links | 50 |
| `--pet-path` | Path to the Python Environment Tools executable | "/usr/lib/rstudio-server/bin/positron-server/bundled/extensions/positron-python/python-env-tools/pet" |
| `--timeout` | Timeout for external commands in seconds | 10 |


## Example Usage

```bash
# Basic usage with default paths
inspector

# Specify custom paths for Python and R
inspector --python-paths /opt/python --r-paths /opt/R
```

## Discovery Types 

### Python 

Python discovery utilizes a Python Environment Tracker (PET) client to identify and inspect Python environments. This tool uses the version bundled with positron and acts as a wrapper around a cli invocation of the PET tool.

The Python discovery process is designed to handle multiple Python installations and various environment types (system Python, virtual environments, conda environments) that might exist within a cluster environment.

### R

R discovery is performed through a systematic search and validation process designed to identify R installations in the environment. The process works as follows:

1. **Path Collection**: The system collects potential R executable paths from:
   - User-specified paths provided in configuration
   - Common Linux system locations (`/usr/bin/R`, `/usr/local/bin/R`)
   - PATH environment variable using `exec.LookPath("R")`

2. **Executable Validation**: For each potential path, the system validates whether it's a proper R executable by checking:
   - If the file is named "R"
   - If it exists and is a regular file (resolving symlinks if necessary)
   - If it has executable permissions

3. **Directory Structure Analysis**: The system analyzes directory structures to find R executables:
   - Checks for direct paths to R executables
   - Looks for R in `bin` subdirectories (e.g., `/opt/R/4.1.2/bin/R`)
   - Recursively checks first-level subdirectories to find version-specific installations

4. **Version Detection**: For each validated R executable, the system determines its version by:
   - Running the R executable with `--version` flag
   - Parsing the output to extract the version number (e.g., "4.1.2")

The discovery process captures the R executable path, parent directory path, version number, and source of discovery for each detected R installation.