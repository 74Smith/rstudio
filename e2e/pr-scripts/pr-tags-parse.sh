#!/bin/bash
# Script to parse tags from a GitHub Pull Request description
# Usage: bash pr-tags-parse.sh

set -e

# Fetch GitHub repository and PR number from the environment
REPO="${GITHUB_REPOSITORY}"
PR_NUMBER="${GITHUB_PR_NUMBER:-${GITHUB_EVENT_PULL_REQUEST_NUMBER}}"
GITHUB_TOKEN="${GITHUB_TOKEN}"

# Validate required environment variables
if [[ -z "$REPO" || -z "$PR_NUMBER" || -z "$GITHUB_TOKEN" ]]; then
  echo "Error: Missing required environment variables."
  echo "Ensure the following are set: GITHUB_REPOSITORY, GITHUB_PR_NUMBER or GITHUB_EVENT_PULL_REQUEST_NUMBER, GITHUB_TOKEN."
  exit 1
fi

# Fetch the PR body using the GitHub CLI
echo "Fetching PR body for ${REPO} #${PR_NUMBER}..."
PULL_REQUEST_BODY=$(gh api repos/${REPO}/pulls/${PR_NUMBER} --header "Authorization: token $GITHUB_TOKEN" --jq '.body')

# Handle empty PR body
if [[ -z "$PULL_REQUEST_BODY" ]]; then
  echo "PR body is empty. Using default tag @:smoke"
  TAGS="@:smoke"
else
  # Sanitize the PR BODY by removing newlines and escaping double quotes
  PR_BODY=$(echo "$PULL_REQUEST_BODY" | tr '\n' ' ' | sed 's/"/\\"/g')

  echo "Parsing tags from PR body..."

  # Check if @:all is present in the PR body
  if echo "$PR_BODY" | grep -q "@:all"; then
    echo "Found @:all tag in PR body. Setting to run all tests."
    TAGS="" # Empty string means run all tests
  else
    # Parse tags starting with '@:'
    TAGS=$(echo "$PR_BODY" | grep -o "@:[a-zA-Z0-9_-]*" | tr '\n' ',' | sed 's/,$//')

    # Always add @:smoke if not already included
    if [[ ! "$TAGS" =~ "@:smoke" ]]; then
      if [[ -n "$TAGS" ]]; then
        TAGS="@:smoke,$TAGS"
      else
        TAGS="@:smoke"
      fi
    fi
  fi
fi

# Output the tags
echo "Extracted Tags: $TAGS"

# Save tags to GITHUB_OUTPUT for use in GitHub Actions
if [[ -n "$GITHUB_OUTPUT" ]]; then
  echo "tags=$TAGS" >> "$GITHUB_OUTPUT"
else
  echo "Warning: GITHUB_OUTPUT is not set. Tags will not be available to the workflow."
fi
