# GitHub Actions

This directory contains reusable composite actions for GitHub workflows.

## Available Actions

### get-version-metadata

Extracts version information and metadata from the repository.

**Usage:**
```yaml
- uses: ./.github/actions/get-version-metadata
  id: version
```

**Outputs:**
- `version`: Full version string (e.g., `2026.02.0-daily+7.pro15`)
- `version_major`: Major version number
- `version_minor`: Minor version number
- `version_patch`: Patch version number
- `version_suffix`: Version suffix (e.g., `daily+7.pro15`)
- `flower`: Release flower name (e.g., `globemaster-allium`)
- `is_pro`: Whether this is a Pro version (`true` or `false`)
- `commit_hash`: Full commit hash

**Implementation:**
- Uses `docker/jenkins/rstudio-version.sh` to generate version strings
- Reads flower name from `version/RELEASE`

### generate-build-matrix

Generates a GitHub Actions build matrix for Docker image builds.

**Usage:**
```yaml
- uses: ./.github/actions/generate-build-matrix
  id: matrix
  with:
    os_filter: 'all'        # or 'jammy,rhel8' or 'all'
    arch_filter: 'all'      # or 'x86_64,arm64' or 'all'
```

**Inputs:**
- `os_filter`: Comma-separated list of OS names or `all` (default: `all`)
  - Available OS: `jammy`, `rhel8`, `rhel9`, `opensuse15`, `fedora36`
- `arch_filter`: Comma-separated list of architectures or `all` (default: `all`)
  - Available architectures: `x86_64`, `arm64`

**Outputs:**
- `matrix`: JSON build matrix for use with `strategy.matrix`

**Example output:**
```json
{
  "include": [
    {"os": "jammy", "arch": "x86_64", "docker_arch": "amd64"},
    {"os": "jammy", "arch": "arm64", "docker_arch": "arm64"}
  ]
}
```

**Implementation:**
- Excludes unsupported combinations (e.g., `opensuse15` + `arm64`)
- Maps architectures to Docker platform names (`x86_64` → `amd64`, `arm64` → `arm64`)

## Testing Actions Locally

Both actions include shell scripts that can be tested independently:

### Testing Shell-Based Actions

Shell-based actions can be tested directly:

```bash
# Test version extraction
.github/actions/get-version-metadata/extract-version.sh

# Test matrix generation with all platforms
.github/actions/generate-build-matrix/generate-matrix.sh

# Test matrix generation with filters
.github/actions/generate-build-matrix/generate-matrix.sh "jammy,rhel8" "x86_64"
```
