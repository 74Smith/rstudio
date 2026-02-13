# RStudio Pro Repository Information

This document provides key information about the RStudio Pro repository structure, build commands, testing procedures, and other important details that will help Claude assist you more effectively.

## Project Structure

The RStudio Pro repository is organized into multiple services written in different programming languages. The main source code is under the `src` directory with the following structure:

## Code Style
- Relevant comments are helpful - but don't write placeholder comments whenever you remove/change code from a files. I can find out what you did by looking at the diff.
- Use consistent naming conventions and formatting.

### Languages and Services

1. **C++ (`src/cpp/`)** - Core server components:
   - Server: Main RStudio server implementation (`server/`)
   - Session: R session management (`session/`)
   - Core: Shared core functionality (`core/`)
   - Monitor: System monitoring services (`monitor/`)
   - User Services: Authentication and user management (`server/user_service/`)
   - Database: Database connections and management (`server/db/`)

2. **Go (`src/go/`)** - Backend services:
   - Admin UI: Administrative interface (`admin_ui/`)
   - Database Migration: DB schema management (`db_migrate/`)
   - User Service: User authentication and management (`user_service/`)
   - Supervisor: Process management (`supervisor/`)
   - Git Credential: Git authentication helper (`git-credential/`)
   - RPC: Remote procedure call implementation (`rpc/`)

3. **Java/GWT (`src/gwt/`)** - Web interface:
   - Main web-based IDE interface using Google Web Toolkit
   - Client-side components and UI elements

4. **Node.js (`src/node/`)** - JavaScript services:
   - Desktop: Desktop application components (`desktop/`)
   - Security scanning: Snyk security scanning integration (`snyk-scan/`)

5. **Rust (`src/rust/`)** - System services:
   - User Service NSS: Name service switch integration (`user_service_nss/`)

6. **Tools (`src/tools/`)** - Build and development utilities

## Testing

- ALWAYS write tests before implementing a fix.
- ALWAYS run tests from inside the dev container.

## Github

- MOST repos are private - so you need to use `gh` to access them.

## Git Policy

- **NEVER** commit changes using `git commit`
- **NEVER** push changes to the remote repository using `git push`
- Always let the user review, commit, and push changes manually
- If the user asks you to commit or push, remind them of this policy and let them do it manually

## GitHub Actions Workflows

GitHub Actions workflows are organized in `.github/workflows/`:

### Release Workflows

Release-related workflows should be placed at the root level of `.github/workflows/` with the naming pattern `release-*.yml`:

- **`.github/workflows/release-update-docs.yml`** - Updates documentation for releases
- **`.github/workflows/release-update-dailies.yml`** - Updates the dailies site (latest-builds) and featured branch
- **`.github/workflows/release/stable-build-deploy/stable-build-deploy.yml`** - Exception: Complex workflows with multiple files can use a subdirectory

### Composite Actions

Reusable composite actions are stored in `.github/actions/`:

- **`.github/actions/release/docs-rstudio-com/`** - Actions for updating docs.rstudio.com
- **`.github/actions/release/latest-builds/`** - Actions for updating the latest-builds (dailies) repository
  - `create-release-file/` - Creates release markdown files
  - `update-featured-branch/` - Updates the featured branch flag

Each composite action directory should contain:
- `action.yml` - The action definition
- Python script(s) for the implementation
- `*_test.py` - Unit tests
- `requirements.txt` - Python dependencies
- `.snyk` - Snyk policy file to exclude scripts from static analysis (see Snyk section below)

### Python Path Imports in Release Actions

Shared modules (`version_utils`, `release_name`, `binaries/binaries_config`) live at `.github/actions/release/`. When importing them from scripts in subdirectories, always use `Path(__file__).resolve().parents[N]` where `N` is the number of directory levels between the script and `.github/actions/release/`:

```python
# Script at .github/actions/release/foo/script.py (1 level deep)
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

# Script at .github/actions/release/foo/bar/script.py (2 levels deep)
sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
```

Do NOT use chained `.parent.parent.parent` -- always use the `.resolve().parents[N]` form for consistency.

### Snyk Policy Files

Each composite action directory with Python scripts should include a `.snyk` policy file to exclude scripts from Snyk static code analysis. These scripts run in GitHub Actions CI with controlled inputs, so Snyk findings about path traversal or SSRF from env vars / CLI args are false positives in this context.

```yaml
# Snyk (https://snyk.io) policy file, patches or ignores known vulnerabilities.
version: v1.25.0
ignore: {}
patch: {}
exclude:
  global:
    - ./script_name.py
```

## Build & Test Commands

### C++ Services

The C++ services are more complex and should always be built using the CMake build system from within the dev container. Never attempt to build them independently.

**IMPORTANT:** The build, install, and restart steps MUST be performed sequentially. Each step must complete successfully before proceeding to the next step. If any step fails, it blocks the entire process.

```bash
# 1. Build all targets (wait for completion)
/usr/local/bin/cmake --build /build --config Debug --target all -j $(nproc) -- 

# 2. Install all targets (only after successful build)
/usr/local/bin/cmake --build /build --config Debug --target install -j $(nproc) -- 

# 3. Restart services (only after successful install)
supervisorctl restart all
```

#### Handling Large Output and Long Build Times

Building all C++ targets can take a significant amount of time and produce extensive output. To manage this:

1. Redirect output to `/dev/null` to discard logs (recommended) unless you need to debug issues:
   ```bash
   # Build while discarding output (preferred approach)
   /usr/local/bin/cmake --build /build --config Debug --target all -j 7 -- > /dev/null 2>&1
   
   # Install while discarding output (preferred approach)
   /usr/local/bin/cmake --build /build --config Debug --target install -j 7 -- > /dev/null 2>&1
   ```

2. Only save logs when debugging build issues:
   ```bash
   # Build with output redirection only when debugging problems
   /usr/local/bin/cmake --build /build --config Debug --target all -j 7 -- > build_output.log> 2>&1
   
   # Check for errors in the build output
   grep -i "error:" build_output.log
   ```

3. Use `nohup` for long-running builds that should continue even if your connection drops:
   ```bash
   # Start build in background with nohup, discarding output
   nohup /usr/local/bin/cmake --build /build --config Debug --target all -j 7 -- > /dev/null 2>&1 &
   
   # Check if build process is still running
   ps aux | grep cmake
   ```

3. Build specific targets instead of all targets when possible:
   ```bash
   # Example building just the session component
   /usr/local/bin/cmake --build /build --config Debug --target rsession -j 7 --
   ```

4. Increase the thread count on systems with more cores by adjusting the `-j` parameter.

#### Service Deployment & Restart

After installing services using the CMake install command, you need to restart the services for your changes to take effect. This is handled through the supervisor process manager:

```bash
# Restart all services
supervisorctl restart all

# Check status of services
supervisorctl status
```

These supervisor commands work when run inside the dev container, but you can also run them via Docker exec as shown in the "Dev container commands" section.

### Go Services

Go services can be built and tested directly from the service directories using standard Go commands:

```bash
# Navigate to a Go service directory
cd /workspace/src/go/[service_name]  # e.g., cd /workspace/src/go/admin_ui

# Build the service
go build

# Run tests for the service
go test ./...

# Update dependencies
go mod tidy
```

You can also build Go services through the CMake build system when inside the dev container.

### Rust Services

Rust services use Cargo for building and testing:

```bash
# Navigate to a Rust service directory
cd /workspace/src/rust/[service_name]  # e.g., cd /workspace/src/rust/user_service_nss

# Build the service
cargo build

# Run tests
cargo test

# Build for release
cargo build --release
```

## Devcontainer Development

This project uses VS Code devcontainers for development. Claude code may be running in the dev container or on the local filesystem. The code is mounted between the two locations.

- Source code is accessible in both environments through bind mounts
- Local path: `/<some path to main code directory>/rstudio-pro/`
- Container path: `/workspace` or similar
- If running locally artifacts in container volumes may not be visible to Claude
- Container-specific tools and environment settings are not available to Claude
