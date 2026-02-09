# Add Release Workflow Skill

Provides code templates for adding a new automated release workflow.

**See `.github/workflows/README.md` for:**
- Architecture and patterns
- Testing instructions
- Troubleshooting
- Best practices

## Step-by-Step Guide

### 1. Create the Top-Level Workflow

Create `.github/workflows/release-update-{target-repo-name}.yml`:

```yaml
name: Release - Update {Target Repo Name}

on:
  workflow_dispatch:
    inputs:
      os-version:
        description: 'RStudio version (e.g., 2026.01.0+392)'
        required: true
        type: string
      pro-version:
        description: 'RStudio Pro version (e.g., 2026.01.0+392.pro5)'
        required: true
        type: string
      dry-run:
        description: 'Run in dry-run mode (tests only, no PR)'
        required: false
        type: boolean
        default: true
      reviewers:
        description: 'Comma-separated list of GitHub usernames to request review from'
        required: false
        type: string
  workflow_call:
    inputs:
      os-version:
        description: 'RStudio version (e.g., 2026.01.0+392)'
        required: true
        type: string
      pro-version:
        description: 'RStudio Pro version (e.g., 2026.01.0+392.pro5)'
        required: true
        type: string
      dry-run:
        description: 'Run in dry-run mode (tests only, no PR)'
        required: false
        type: boolean
        default: true
      reviewers:
        description: 'Comma-separated list of GitHub usernames to request review from'
        required: false
        type: string
      workflow-ref:
        description: 'Git ref to checkout for workflow actions'
        required: false
        type: string
    outputs:
      pr-url:
        description: "URL of the created pull request"
        value: ${{ jobs.release-update-{target-repo-name}.outputs.pr-url }}
      pr-number:
        description: "Number of the created pull request"
        value: ${{ jobs.release-update-{target-repo-name}.outputs.pr-number }}
      result-url:
        description: "URL of the created PR or the repository pulls page in dry-run mode"
        value: ${{ jobs.release-update-{target-repo-name}.outputs.result-url }}
    secrets:
      RELEASE_APP_ID:
        required: true
      RELEASE_APP_PRIVATE_KEY:
        required: true

permissions:
  contents: write
  pull-requests: write

jobs:
  release-update-{target-repo-name}:
    runs-on: ubuntu-latest
    outputs:
      pr-url: ${{ steps.create-pr.outputs.pull-request-url }}
      pr-number: ${{ steps.create-pr.outputs.pull-request-number }}
      result-url: ${{ steps.set-result-url.outputs.url }}
    steps:
      - name: Generate GitHub App token
        id: app-token
        uses: actions/create-github-app-token@v1
        with:
          app-id: ${{ secrets.RELEASE_APP_ID }}
          private-key: ${{ secrets.RELEASE_APP_PRIVATE_KEY }}
          owner: rstudio
          repositories: {target-repo-name}

      - name: Check out rstudio-pro repository (for actions)
        uses: actions/checkout@v6
        with:
          path: rstudio-pro
          ref: ${{ inputs.workflow-ref }}

      - name: Check out {target-repo-name} repository
        uses: actions/checkout@v6
        with:
          repository: rstudio/{target-repo-name}
          token: ${{ steps.app-token.outputs.token }}
          path: target-repo  # This must match REPO_PATH in Python scripts

      # Add steps for each action you need to run
      - name: Update {specific thing}
        uses: ./rstudio-pro/.github/actions/release/{target-repo-name}/update-{thing}
        with:
          os-version: ${{ inputs.os-version }}
          pro-version: ${{ inputs.pro-version }}
          dry-run: ${{ inputs.dry-run }}

      - name: Show changes (dry-run)
        if: ${{ inputs.dry-run == true }}
        run: |
          cd target-repo
          git diff

      - name: Sanitize version for branch name
        id: sanitize
        run: |
          SANITIZED=$(echo "${{ inputs.pro-version }}" | tr '+' '-' | tr '.' '-')
          echo "branch_suffix=$SANITIZED" >> $GITHUB_OUTPUT

      - name: Create Pull Request
        id: create-pr
        uses: peter-evans/create-pull-request@v8
        if: ${{ inputs.dry-run == false }}
        with:
          token: ${{ steps.app-token.outputs.token }}
          path: target-repo
          commit-message: |
            Update {target repo} to ${{ inputs.os-version }} / ${{ inputs.pro-version }}

            - Description of what was updated
          branch: update-{target-repo}-${{ steps.sanitize.outputs.branch_suffix }}
          delete-branch: true
          title: 'Update {target repo} to version ${{ inputs.os-version }} / ${{ inputs.pro-version }}'
          body: |
            ## Version Update

            This PR updates {target repo} for the release:

            - **OS Version**: ${{ inputs.os-version }}
            - **Pro Version**: ${{ inputs.pro-version }}

            ### Files Updated

            - List files that were updated

            ### Testing

            Please verify:
            - Test checklist items

            Generated by GitHub Actions
          labels: |
            automated
          reviewers: ${{ inputs.reviewers }}

      - name: Set result URL
        id: set-result-url
        run: |
          if [ "${{ inputs.dry-run }}" = "true" ]; then
            echo "url=https://github.com/rstudio/{target-repo-name}/pulls" >> $GITHUB_OUTPUT
          else
            echo "url=${{ steps.create-pr.outputs.pull-request-url }}" >> $GITHUB_OUTPUT
          fi
```

**Important:**
- Include both `workflow_dispatch` and `workflow_call` triggers for Release - All integration
- Not all workflows need both `os-version` and `pro-version` - include only what your action requires
- Use `pro-version` for sanitizing branch names (it's more specific)

### 2. Create Repo-Specific Actions

For each update operation, create an action directory:

`.github/actions/release/{target-repo-name}/update-{thing}/`

#### 2a. Create `action.yml`

```yaml
name: 'Update {Thing}'
description: 'Update {specific thing} in {target repo}'

inputs:
  os-version:
    description: 'RStudio version (e.g., 2026.01.0+392)'
    required: true
  pro-version:
    description: 'RStudio Pro version (e.g., 2026.01.0+392.pro5)'
    required: true
  dry-run:
    description: 'Run in dry-run mode (tests and updates, no PR)'
    required: false
    default: 'true'

outputs:
  updated:
    description: 'Whether files were updated'
    value: ${{ steps.update.outputs.updated }}

runs:
  using: 'composite'
  steps:
    - name: Set up Python
      uses: actions/setup-python@v5
      with:
        python-version: '3.11'

    - name: Install dependencies
      shell: bash
      run: |
        pip install -r ${{ github.action_path }}/requirements.txt

    - name: Run tests
      if: ${{ inputs.dry-run == 'true' }}
      shell: bash
      run: |
        cd ${{ github.action_path }}
        pytest update_{thing}_test.py -v

    - name: Update files
      id: update
      # Note: This should run in both dry-run and normal modes
      # Files must be updated so the workflow can show diff (dry-run) or create PR (normal)
      shell: bash
      run: |
        python ${{ github.action_path }}/update_{thing}.py \
          --os-version "${{ inputs.os-version }}" \
          --pro-version "${{ inputs.pro-version }}"
        echo "updated=true" >> $GITHUB_OUTPUT
```

#### 2b. Create `requirements.txt`

```
pytest>=7.0.0
pyyaml>=6.0
```

Add any other dependencies your script needs.

#### 2c. Create `update_{thing}.py`

```python
#!/usr/bin/env python3
"""
Update {thing} in {target repo} for a release.
"""
import argparse
import sys
from pathlib import Path

# Constants
REPO_PATH = 'target-repo'


def update_thing(os_version: str, pro_version: str) -> bool:
    """
    Update {thing} with the new version.

    Args:
        os_version: OS version (e.g., 2026.01.0+392)
        pro_version: Pro version (e.g., 2026.01.0+392.pro5)

    Returns:
        True if files were updated successfully
    """
    repo_path = Path(REPO_PATH)

    if not repo_path.exists():
        print(f"Error: Repository path {repo_path} does not exist")
        return False

    # Implementation here
    # Read files from repo_path
    # Update them with version information
    # Write them back
    return True


def main():
    parser = argparse.ArgumentParser(description="Update {thing} for release")
    parser.add_argument("--os-version", required=True, help="OS version")
    parser.add_argument("--pro-version", required=True, help="Pro version")

    args = parser.parse_args()

    success = update_thing(args.os_version, args.pro_version)

    if not success:
        sys.exit(1)


if __name__ == "__main__":
    main()
```

**Important:** The `REPO_PATH` constant must match the `path:` value used in the workflow's checkout step for the target repository. For example:
- If the workflow checks out to `path: latest-builds-repo`, use `REPO_PATH = 'latest-builds-repo'`
- If the workflow checks out to `path: rstudio-web`, use `REPO_PATH = 'rstudio-web'`

Do NOT use CLI arguments like `--repo-path` - hardcode it as a constant.

#### 2d. Create `update_{thing}_test.py`

```python
#!/usr/bin/env python3
"""
Tests for update_{thing}.py
"""
import pytest
from pathlib import Path
import tempfile
import shutil
from unittest.mock import patch
from update_{thing} import update_thing, REPO_PATH


@pytest.fixture
def temp_repo(tmp_path, monkeypatch):
    """Create a temporary repo directory and set it as REPO_PATH."""
    # Create test files in temp directory
    repo_path = tmp_path / "target-repo"
    repo_path.mkdir()

    # Set up test files
    # ...

    # Patch REPO_PATH to use temp directory
    monkeypatch.setattr('update_{thing}.REPO_PATH', str(repo_path))

    return repo_path


def test_update_thing(temp_repo):
    """Test updating {thing}."""
    # Run the update
    result = update_thing("2026.01.0+392", "2026.01.0+392.pro5")

    # Verify the result
    assert result is True

    # Verify files were updated correctly
    # assert (temp_repo / "file.txt").read_text() == "expected content"


if __name__ == "__main__":
    pytest.main([__file__, "-v"])
```

### 3. Integrate with Release Script (Optional)

**Note:** If your workflow is integrated into Release - All, you may not need standalone release script integration.

For workflows that need to run independently:

#### 3a. Create a WorkflowRunConfig class

In `scripts/release/release_common.py`:

```python
class {TargetRepo}WorkflowRunConfig(WorkflowRunConfig):
    def __init__(self, pro_version: str, pr_tracker: PRTracker) -> None:
        super().__init__(
            "rstudio/{target-repo-name}",
            "release-update-{target-repo-name}",
            pr_tracker
        )
```

#### 3b. Create a step function

In `scripts/release/publish_release_v2.py`:

```python
def {target_repo}_update_and_open_pr(
    output_writer: Any,
    step_num: int,
    release: str,
    reviewers: Optional[str],  # Single reviewers arg used for all PRs
    env_github_token: str,
    pr_tracker: Any,
    dry_run: bool = False,
    **kw: Any
) -> None:
    """Update {target repo} via GitHub Actions workflow and track the PR."""
    mode_text = "dry-run" if dry_run else "normal"
    output_writer.begin(step_num, f"Updating {target repo} via GitHub Actions ({mode_text} mode)")

    # Extract version info from release
    os_version = release.split('.pro')[0].replace('+', '-')

    inputs = {
        "os-version": os_version,
        "pro-version": release,
        "dry-run": github_boolean(dry_run),
        "reviewers": reviewers if reviewers else "",  # Pass through to workflow
    }

    # Create config and run workflow
    config = {TargetRepo}WorkflowRunConfig(release, pr_tracker)
    run_workflow_and_track_pr(output_writer, env_github_token, inputs, config)
```

#### 3c. Add to STEPS list

In `scripts/release/publish_release_v2.py`:

```python
{TARGET_REPO}_STEPS = [
    {target_repo}_update_and_open_pr,
]

# Add to appropriate section of STEPS
STEPS = (
    DEPLOY_STEPS
    + ESCROW_STEPS
    + RSTUDIO_DASH_COM_STEPS
    + UPDATE_DOCS_STEPS
    + {TARGET_REPO}_STEPS  # Add here in the appropriate order
    + UPDATE_LINKS_STEPS
    + RSTUDIO_RELEASE_TAG_STEPS
)
```

## Release - All Integration

To integrate your new workflow into Release - All:

1. Ensure workflow has `workflow_call` trigger (see template above)
2. Add job to `.github/workflows/release-all.yml`:
   ```yaml
   update-{target-repo}:
     needs: setup
     uses: ./.github/workflows/release-update-{target-repo}.yml
     with:
       os-version: ${{ needs.setup.outputs.os-version }}
       pro-version: ${{ needs.setup.outputs.pro-version }}
       dry-run: ${{ needs.setup.outputs.dry-run == 'true' }}
       reviewers: ${{ needs.setup.outputs.reviewers }}
       workflow-ref: ${{ needs.setup.outputs.workflow-ref }}
     secrets:
       RELEASE_APP_ID: ${{ secrets.RELEASE_APP_ID }}
       RELEASE_APP_PRIVATE_KEY: ${{ secrets.RELEASE_APP_PRIVATE_KEY }}
   ```
3. Add to `summary` job's `needs` list
4. Add to debug output section
5. Add to results summary table

## Examples

See `.github/workflows/README.md` for all workflow examples.

## Quick Checklist

- [ ] Create workflow file (`.github/workflows/release-update-{repo}.yml`)
- [ ] Add both `workflow_dispatch` and `workflow_call` triggers
- [ ] Add `result-url` output and `workflow-ref` input
- [ ] Create action(s) (`.github/actions/release/{repo}/update-{thing}/`)
- [ ] Write Python script with `REPO_PATH` constant
- [ ] Write tests (`*_test.py`)
- [ ] Add to Release - All workflow if appropriate
- [ ] Test locally, then in dry-run mode

See `.github/workflows/README.md` for detailed best practices and troubleshooting.
