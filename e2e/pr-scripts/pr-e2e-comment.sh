#!/bin/bash
# Script to update or create a PR comment with E2E test tags
# Usage: bash ./scripts/pr-e2e-comment.sh "<tags>"

set -e

TAGS="$1"

# Fetch GitHub repository and PR number from the environment
REPO="${GITHUB_REPOSITORY}"
PR_NUMBER="${GITHUB_PR_NUMBER:-${GITHUB_EVENT_PULL_REQUEST_NUMBER}}"
GITHUB_TOKEN="${GITHUB_TOKEN}"

if [ -z "$PR_NUMBER" ]; then
  echo "Error: PR number not found in the environment."
  exit 1
fi

if [ -z "$GITHUB_TOKEN" ]; then
  echo "Error: GITHUB_TOKEN is not set."
  exit 1
fi

COMMENT_MARKER="<!-- Workbench E2E Tests -->"

# Fetch existing comments on the PR
COMMENTS=$(gh api repos/${REPO}/issues/${PR_NUMBER}/comments --header "Authorization: token $GITHUB_TOKEN")

# Check if a comment with the marker already exists
COMMENT_ID=$(echo "$COMMENTS" | jq -r ".[] | select(.body | contains(\"$COMMENT_MARKER\")) | .id")

# Format the tags with individual backticks, or use default
if [ -z "$TAGS" ]; then
  FORMATTED_TAGS="\`@:all\`"
else
  FORMATTED_TAGS=$(echo "$TAGS" | sed 's/,/ /g' | sed 's/@:/\`@:/g' | sed 's/ /\` /g' | sed 's/$/\`/')
fi

# Build the new comment body
NEW_COMMENT=$(cat <<EOF
${COMMENT_MARKER}

**Workbench E2E Tests** 🚀

This PR will run tests tagged with: ${FORMATTED_TAGS}

<details>
<summary>Available tags</summary>

- \`@:smoke\` - Quick smoke tests (always runs)
- \`@:homepage\` - Homepage tests
- \`@:rstudio\` - RStudio Pro tests
- \`@:vscode\` - VS Code tests
- \`@:positron\` - Positron tests
- \`@:jupyterlab\` - JupyterLab tests
- \`@:all\` - Run all tests

</details>

<details>
<summary>How to use</summary>

Add tags to your PR description (e.g., \`@:rstudio @:vscode\`). Multiple tags can be combined.

> **Note:** Tags must be added to the PR description **before** the workflow starts. If you add/change tags, push a new commit or restart the workflow.

</details>
EOF
)

if [ -n "$COMMENT_ID" ]; then
  # Update the existing comment
  echo "Updating existing comment (ID: $COMMENT_ID)..."
  gh api repos/${REPO}/issues/comments/$COMMENT_ID \
    -X PATCH \
    -F body="$NEW_COMMENT" \
    --header "Authorization: token $GITHUB_TOKEN"
else
  # Create a new comment
  echo "Creating a new comment..."
  gh api repos/${REPO}/issues/${PR_NUMBER}/comments \
    -F body="$NEW_COMMENT" \
    --header "Authorization: token $GITHUB_TOKEN"
fi
