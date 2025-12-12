#!/bin/bash
set -euo pipefail

# Script to generate a GitHub Actions build matrix for Docker image builds
# Usage: generate-build-matrix.sh [os_filter] [arch_filter]
#   os_filter: comma-separated list of OS names or 'all' (default: all)
#   arch_filter: comma-separated list of architectures or 'all' (default: all)

# Define the full matrix
OS_LIST=("jammy" "rhel8" "rhel9" "opensuse15" "fedora36")
ARCH_LIST=("x86_64" "arm64")

# Get filters from arguments or environment
OS_FILTER="${1:-${OS_FILTER:-all}}"
ARCH_FILTER="${2:-${ARCH_FILTER:-all}}"

# Filter OS list
if [ "$OS_FILTER" != "all" ]; then
  IFS=',' read -ra OS_LIST <<< "$OS_FILTER"
fi

# Filter ARCH list
if [ "$ARCH_FILTER" != "all" ]; then
  IFS=',' read -ra ARCH_LIST <<< "$ARCH_FILTER"
fi

# Build matrix using jq
jq -n -c \
  --argjson os_list "$(printf '%s\n' "${OS_LIST[@]}" | jq -R . | jq -s .)" \
  --argjson arch_list "$(printf '%s\n' "${ARCH_LIST[@]}" | jq -R . | jq -s .)" \
  '{
    include: [
      $os_list[] as $os |
      $arch_list[] as $arch |
      # Exclude opensuse15 + arm64 (not supported)
      select(($os == "opensuse15" and $arch == "arm64") | not) |
      {
        os: $os,
        arch: $arch,
        docker_arch: (if $arch == "x86_64" then "amd64" else "arm64" end)
      }
    ]
  }'
