#!/usr/bin/env bash

# bump-release-version.sh
#
# Bumps the PATCH version file for a release branch after a release has been published.
# This prepares the release branch to start building patches.
#
# Usage:
#   ./bump-release-version.sh [--dry-run]
#
# Options:
#   --dry-run    Show what would be changed without modifying files
#
# This script should be run from the root directory of the repository on the release branch
# that needs its version bumped.
#
# Example:
#   git checkout v2025.09
#   .github/workflows/release/bump-release-version.sh
#   git add version/PATCH
#   git commit -m "Bump PATCH version to 1"
#   git push

set -e

# Default options
DRY_RUN=false

# Parse command line arguments
while [[ "$#" -gt 0 ]]; do
    case $1 in
        --dry-run)
            DRY_RUN=true
            shift
            ;;
        -h|--help)
            echo "Usage: $0 [--dry-run]"
            echo ""
            echo "Options:"
            echo "  --dry-run    Show what would be changed without modifying files"
            exit 0
            ;;
        *)
            echo "Unknown option: $1" >&2
            echo "Use --help for usage information" >&2
            exit 1
            ;;
    esac
done

# Path to the PATCH version file
PATCH_FILE="version/PATCH"

# Verify the PATCH file exists
if [ ! -f "$PATCH_FILE" ]; then
    echo "ERROR: $PATCH_FILE not found" >&2
    echo "Please run this script from the root of the repository" >&2
    exit 1
fi

# Read current PATCH value (strip whitespace)
CURRENT_PATCH=$(cat "$PATCH_FILE" | tr -d '[:space:]')

# Validate that PATCH is a number
if ! [[ "$CURRENT_PATCH" =~ ^[0-9]+$ ]]; then
    echo "ERROR: Invalid PATCH value '$CURRENT_PATCH' in $PATCH_FILE" >&2
    echo "Expected a numeric value" >&2
    exit 1
fi

# Calculate new PATCH value
NEW_PATCH=$((CURRENT_PATCH + 1))

# Show what will be done
echo "Current PATCH version: $CURRENT_PATCH"
echo "New PATCH version: $NEW_PATCH"

if [ "$DRY_RUN" = true ]; then
    echo ""
    echo "[DRY RUN] Would update $PATCH_FILE from $CURRENT_PATCH to $NEW_PATCH"
    echo "[DRY RUN] No files were modified"
    exit 0
fi

# Update the PATCH file
echo "$NEW_PATCH" > "$PATCH_FILE"

echo ""
echo "✓ Successfully updated $PATCH_FILE from $CURRENT_PATCH to $NEW_PATCH"
echo ""
echo "Next steps:"
echo "  1. Review the changes: git diff $PATCH_FILE"
echo "  2. Commit the changes: git add $PATCH_FILE && git commit -m 'Bump PATCH version to $NEW_PATCH'"
echo "  3. Push to remote: git push"
