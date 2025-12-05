#!/bin/bash
# Transform tags into Playwright grep pattern
# Usage: bash scripts/pr-tags-transform.sh "<tags>"
# Example: bash scripts/pr-tags-transform.sh "@:smoke,@:rstudio"

TAGS="$1"

echo "Input Tags: '$TAGS'"

# If tags are empty, run all tests
if [[ -z "$TAGS" ]]; then
  echo "Running all tests (no grep filter)"
  echo "PW_TAGS=" >> $GITHUB_ENV
  exit 0
fi

# Remove duplicates and sort
TAGS=$(echo "$TAGS" | tr ',' '\n' | sort -u | tr '\n' ',' | sed 's/,$//')

# Convert to Playwright grep pattern
# Example: "@:smoke,@:rstudio" becomes "(@smoke|@rstudio)"
GREP_PATTERN=$(echo "$TAGS" | sed 's/://g' | tr ',' '|' | sed 's/^/(@/' | sed 's/$/)/')

echo "Output Grep Pattern: '$GREP_PATTERN'"
echo "PW_TAGS=$GREP_PATTERN" >> $GITHUB_ENV
