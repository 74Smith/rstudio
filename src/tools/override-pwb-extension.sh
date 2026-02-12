#!/usr/bin/env bash

#
# override-pwb-extension.sh
#
# Overrides or validates the Posit Workbench extension bundled with Positron.
#
# For Daily/Hourly builds: downloads the latest extension from CDN and replaces the
# bundled version in the Positron install directory.
#
# For non-Daily/Hourly builds (Release, Preview, etc.): validates that the bundled
# extension version matches the Workbench calendar version.
#
# Usage: override-pwb-extension.sh <positron-dir> <build-type> <calendar-version> [package-build]
#
#   positron-dir     - Path to the installed positron-server directory
#   build-type       - Build type (e.g., "Daily", "Release", etc.)
#   calendar-version - Workbench calendar version (e.g., "2026.04")
#   package-build    - "1" if this is a CI package build, empty/unset for local dev builds.
#                      Controls error strictness: CDN failures are fatal for package builds,
#                      warnings for local builds.
#

set -e

POSITRON_DIR="$1"
BUILD_TYPE="$2"
CALENDAR_VERSION="$3"
PACKAGE_BUILD="$4"

CDN_BASE="https://cdn.posit.co/pwb-components/extension"
EXT_DIR="${POSITRON_DIR}/extensions/rstudio.rstudio-workbench"

if [ -z "$POSITRON_DIR" ] || [ -z "$BUILD_TYPE" ] || [ -z "$CALENDAR_VERSION" ]; then
    echo "ERROR: Usage: override-pwb-extension.sh <positron-dir> <build-type> <calendar-version> [package-build]"
    exit 1
fi

if [ ! -d "$EXT_DIR" ]; then
    echo "WARNING: PWB extension directory not found at ${EXT_DIR}, skipping override/validation"
    exit 0
fi

# Strip leading zero from the month portion of the calendar version for comparison.
# Workbench uses "2026.04" but the extension uses "2026.4" for semver compatibility.
normalize_calendar_version() {
    local version="$1"
    local year month
    year=$(echo "$version" | cut -d. -f1)
    month=$(echo "$version" | cut -d. -f2)
    # Remove leading zeros from month
    month=$((10#$month))
    echo "${year}.${month}"
}

# Read the version field from the extension's package.json
get_extension_version() {
    jq -r '.version' "${EXT_DIR}/package.json"
}

# Extract YYYY.M from a full extension version like "2026.4.47"
get_extension_calendar_version() {
    local version="$1"
    echo "$version" | cut -d. -f1,2
}

if [ "$BUILD_TYPE" = "Daily" ] || [ "$BUILD_TYPE" = "Hourly" ]; then
    echo "PWB Extension Override: ${BUILD_TYPE} build detected, downloading latest extension from CDN..."

    # Fetch latest.json to discover the current extension version
    LATEST_JSON=$(curl -sfL "${CDN_BASE}/latest.json") || {
        if [ "$PACKAGE_BUILD" = "1" ]; then
            echo "ERROR: Failed to fetch ${CDN_BASE}/latest.json"
            exit 1
        else
            echo "WARNING: Failed to fetch ${CDN_BASE}/latest.json (offline?), skipping override"
            exit 0
        fi
    }

    EXT_VERSION=$(echo "$LATEST_JSON" | jq -r '.version')
    EXT_SHA256=$(echo "$LATEST_JSON" | jq -r '.sha256')

    echo "PWB Extension Override: Latest version is ${EXT_VERSION} (sha256: ${EXT_SHA256})"

    # Check if the bundled version already matches
    CURRENT_VERSION=$(get_extension_version)
    if [ "$CURRENT_VERSION" = "$EXT_VERSION" ]; then
        echo "PWB Extension Override: Bundled version ${CURRENT_VERSION} already matches latest, skipping"
        exit 0
    fi

    echo "PWB Extension Override: Replacing bundled version ${CURRENT_VERSION} with ${EXT_VERSION}"

    # Download the VSIX
    VSIX_URL="${CDN_BASE}/rstudio-workbench-${EXT_VERSION}.vsix"
    VSIX_PATH="/tmp/rstudio-workbench-${EXT_VERSION}.vsix"

    curl -sfL "$VSIX_URL" -o "$VSIX_PATH" || {
        if [ "$PACKAGE_BUILD" = "1" ]; then
            echo "ERROR: Failed to download ${VSIX_URL}"
            exit 1
        else
            echo "WARNING: Failed to download ${VSIX_URL} (offline?), skipping override"
            exit 0
        fi
    }

    # Validate sha256
    ACTUAL_SHA256=$(sha256sum "$VSIX_PATH" | cut -d' ' -f1)
    if [ "$ACTUAL_SHA256" != "$EXT_SHA256" ]; then
        echo "ERROR: SHA256 mismatch for ${VSIX_PATH}"
        echo "  Expected: ${EXT_SHA256}"
        echo "  Actual:   ${ACTUAL_SHA256}"
        rm -f "$VSIX_PATH"
        exit 1
    fi

    # Remove the existing extension and extract the new one.
    # VSIX files are zip archives with extension files under "extension/".
    rm -rf "$EXT_DIR"
    EXTRACT_DIR="/tmp/pwb-ext-override-$$"
    mkdir -p "$EXTRACT_DIR"
    unzip -q "$VSIX_PATH" "extension/*" -d "$EXTRACT_DIR"
    mv "$EXTRACT_DIR/extension" "$EXT_DIR"

    # Clean up
    rm -rf "$EXTRACT_DIR" "$VSIX_PATH"

    echo "PWB Extension Override: Successfully installed extension version ${EXT_VERSION}"

else
    echo "PWB Extension Validation: Non-Daily build (${BUILD_TYPE}), validating extension version..."

    BUNDLED_VERSION=$(get_extension_version)
    BUNDLED_CAL=$(get_extension_calendar_version "$BUNDLED_VERSION")
    EXPECTED_CAL=$(normalize_calendar_version "$CALENDAR_VERSION")

    if [ "$BUNDLED_CAL" != "$EXPECTED_CAL" ]; then
        echo "ERROR: Extension version mismatch!"
        echo "  Bundled extension version: ${BUNDLED_VERSION} (calendar: ${BUNDLED_CAL})"
        echo "  Workbench calendar version: ${CALENDAR_VERSION} (normalized: ${EXPECTED_CAL})"
        echo "  Expected extension version to start with ${EXPECTED_CAL}."
        echo ""
        echo "  The Positron build must be updated with the correct extension version"
        echo "  before branching for release."
        exit 1
    fi

    echo "PWB Extension Validation: Extension version ${BUNDLED_VERSION} matches Workbench calendar version ${CALENDAR_VERSION}"
fi
