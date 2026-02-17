# Update rstudio-pro NEWS Files Action

This composite action merges and rotates NEWS files for the rstudio-pro release branch.

## Purpose

When creating a release branch, this action:

1. Merges `NEWS.md` (RStudio/open source) and `.github/NEWS.md` (Posit Workbench) into a single archived file
2. Creates the merged file at `version/news/NEWS-{version}-{branch}.md`
3. Resets `.github/NEWS.md` to the Posit Workbench template for the next release

**Note**: `NEWS.md` (RStudio) is not reset by this action as it's managed in the open source repository.

## Inputs

| Input             | Description                                                            | Required | Default |
| ----------------- | ---------------------------------------------------------------------- | -------- | ------- |
| `release-version` | Release version in format YYYY.MM.P (e.g., 2026.04.0)                  | Yes      | -       |
| `branch-name`     | Release branch name (lowercase with hyphens, e.g., globemaster-allium) | Yes      | -       |
| `dry-run`         | Run in dry-run mode (tests only, no file updates)                      | No       | true    |

**Version Format Validation**: The `release-version` must match the pattern `YYYY.MM.P` where:

- `YYYY` is a 4-digit year
- `MM` is a zero-padded 2-digit month (01-12)
- `P` is a patch number (one or more digits)

Valid examples: `2026.04.0`, `2025.12.1`, `2024.01.10`
Invalid examples: `26.04.0`, `2026.4.0`, `v2026.04.0`

## Outputs

| Output    | Description                |
| --------- | -------------------------- |
| `updated` | Whether files were updated |

## Implementation Details

The action consists of:

- `action.yml` - Action definition
- `update_news.py` - Python script that performs the merge and rotation with version validation
- `update_news_test.py` - Unit tests (14 tests)
- `requirements.txt` - Python dependencies (pytest, pydantic)

### Simplified Format

The individual NEWS files use a **simplified format** with the product name in the header instead of product subsections:

**NEWS.md**:

```markdown
## RStudio 2026.04.0 "Globemaster Allium" Release Notes

### New

- Feature 1

### Fixed

- Fix 1
```

**.github/NEWS.md**:

```markdown
## Posit Workbench 2026.04.0 "Globemaster Allium" Release Notes

### New

- Feature 1

### Fixed

- Fix 1
```

### Merging Strategy

The merge process **dynamically adds product subsections** to create a clean merged file:

**Merged output** (`version/news/NEWS-2026.04.0-globemaster-allium.md`):

```markdown
## RStudio 2026.04.0 "Globemaster Allium" Release Notes

### New

#### RStudio

- Feature 1

#### Posit Workbench

- Feature 1

### Fixed

#### RStudio

- Fix 1
```

**Key behaviors:**

- Only sections with content are included (empty sections are skipped)
- Only product subsections with content are included (if Posit Workbench has no items, the `#### Posit Workbench` subsection is omitted)
- Placeholder `-` lines are ignored during parsing
- Dependencies section outputs items directly without product subsections

This approach simplifies the individual files while producing a clean, content-focused merged archive file.
