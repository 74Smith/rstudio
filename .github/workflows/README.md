# Release Workflows

This directory contains GitHub Actions workflows for automated release updates to external repositories.

## Architecture

Release automation uses a three-layer architecture:

1. **Workflows** (`.github/workflows/release-*.yml`) - Top-level orchestration
2. **Actions** (`.github/actions/release/{target-repo}/`) - Modular, testable update scripts
3. **Release Script** (`scripts/release/publish_release_v2.py`) - Coordinates all workflows and tracks PRs

## File Organization

```
.github/
├── workflows/
│   ├── release-*.yml                    # Top-level workflows
│   └── post-release-*.yml               # Post-release checks
└── actions/
    └── release/
        ├── binaries/                    # Shared binaries configuration
        │   ├── binaries_config.py
        │   └── data/
        │       ├── platform_metadata.json       # Cross-release platform metadata
        │       └── {branch-name}.json           # Per-branch file configs
        └── {target-repo}/               # Repo-specific actions
            └── update-{thing}/
                ├── action.yml
                ├── update_{thing}.py
                ├── update_{thing}_test.py
                └── requirements.txt
```

## Naming Conventions

- **Release workflows**: `release-*.yml` with names like "Release - Update Docs"
- **Post-release workflows**: `post-release-*.yml` with names like "Post-Release Verify Downloads"
- **Actions**: Organized by target repository, then by update operation
- **Python scripts**: `update_{thing}.py` with matching test file `update_{thing}_test.py`

## Workflow Pattern

All release workflows follow a consistent pattern:

### Standard Inputs
- `os-version` - RStudio OSS version (e.g., `2026.01.0+392`)
- `pro-version` - RStudio Pro version (e.g., `2026.01.0+392.pro5`)
- `current-release-branch` - Release branch name (e.g., `globemaster-allium`) - used by workflows that read binaries config
- `dry-run` - Boolean, defaults to `true` (runs tests, shows diff, no PR)
- `reviewers` - Comma-separated GitHub usernames for PR review

### Workflow Steps
1. Generate GitHub App token for cross-repo access
2. Checkout `rstudio-pro` (for actions) and target repo (for modifications)
3. Run repo-specific actions (each action runs tests in dry-run mode, always updates files)
4. Show git diff (dry-run only)
5. Create PR (non-dry-run only)

### Outputs
- `pr-url` - URL of created pull request
- `pr-number` - PR number for tracking

## Dry-Run Mode

Dry-run mode (`dry-run: true`) is the default and safe for testing:
- ✅ Runs all tests via pytest
- ✅ Updates files in the checked-out repo
- ✅ Shows git diff of changes
- ❌ Does NOT create a pull request

Normal mode (`dry-run: false`):
- ❌ Skips tests (assumes they passed in dry-run)
- ✅ Updates files in the checked-out repo
- ✅ Creates pull request to target repository

## Current Release Workflows

### Orchestration
| Workflow | Purpose |
|----------|---------|
| **Release - All** | Runs all release workflows in parallel - master workflow that calls all workflows below |

### Repository Updates (all integrated into Release - All)
| Workflow | Target Repo | Purpose |
|----------|-------------|---------|
| Release - Update Docs | docs.rstudio.com | Update version refs in documentation |
| Release - Update RStudio Web | rstudio-web | Update version files for web interface |
| Release - Update RStudio Pro | rstudio-pro | Update version and announcement |
| Release - Update RStudio | rstudio | Bump PATCH version for release branch |
| Release - Update RStudio.com | rstudio-com | Update downloads page with new platforms/versions |
| Release - Update AWS Main | aws-main | Update download redirects |
| Release - Update Dailies | latest-builds | Update daily builds site and featured branch |
| Release - Update Helm Chart | helm | Update Helm chart with new image versions |
| Release - Update Docker Products | rstudio-docker-products | Update Docker product configurations |

### Distribution & Publishing (all integrated into Release - All)
| Workflow | Purpose | Notes |
|----------|---------|-------|
| Release - Copy Artifacts | Copy binaries from build bucket to release buckets | Uses binaries config |
| Release - Cloudsmith Upload | Upload packages to Cloudsmith repositories | Uses binaries config |
| Release - Generate SBOM | Generate Software Bill of Materials | Creates SBOM for the release |

### Post-Release Checks (`post-release-*.yml`)
| Workflow | Purpose |
|----------|---------|
| **Post-Release - All** | Runs all post-release checks in parallel and generates a summary |
| Post-Release - Verify Downloads | Verify release binaries are downloadable |
| Post-Release - Verify Downloads JSON | Verify downloads.json contains correct versions |
| Post-Release - Verify Dailies Links | Verify dailies site links are working |
| Post-Release - Verify Docs Updated | Verify documentation has been updated with new versions |

## Binaries Configuration

Several workflows use the shared binaries configuration system:

**Configuration files:**
- `data/platform_metadata.json` - Platform display names, icons, categories (cross-release)
- `data/{branch-name}.json` - File configurations per release branch

**Used by:**
- Release - Copy Artifacts - Determines which files to copy and where
- Release - Cloudsmith Upload - Determines which packages to upload
- Release - Update RStudio.com - Determines which platforms to add to downloads page

See `.github/actions/release/binaries/README.md` for details.

## Adding a New Release Workflow

See the **add-release-workflow** skill in `.claude/commands/` for detailed instructions on creating a new release workflow following the established pattern.

Quick overview:
1. Create workflow file: `.github/workflows/release-{target-repo}.yml`
2. Create action(s): `.github/actions/release/{target-repo}/update-{thing}/`
3. Integrate with release script: Add to `scripts/release/publish_release_v2.py`

## Examples

**Simple workflow** (single action):
- `.github/workflows/release-update-rstudio-web.yml`
- `.github/actions/release/rstudio-web/update-version-files/`

**Complex workflow** (multiple actions):
- `.github/workflows/release-update-docs.yml`
- `.github/actions/release/docs-rstudio-com/update-workbench-versions/`
- `.github/actions/release/docs-rstudio-com/update-variables/`
- `.github/actions/release/docs-rstudio-com/update-previous-versions/`

**Uses binaries config**:
- `.github/workflows/release-update-rstudio-com.yml`
- `.github/actions/release/rstudio-com/update-platform-mappings/`

## Best Practices

1. **Always test dry-run first** - Verify changes before creating PRs
2. **Write comprehensive tests** - Test edge cases and error conditions
3. **Use consistent naming** - Follow established patterns for files and variables
4. **Document inputs** - Clear descriptions in workflow and action files
5. **Handle errors gracefully** - Provide helpful error messages
6. **Keep actions focused** - One action = one update operation
7. **Use shared configurations** - Leverage binaries config when possible
8. **Track all PRs** - Ensure PRs are added to `pr_tracker` for summary reports
