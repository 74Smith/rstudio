# Wait for PR Merge Action

A composite GitHub Action that monitors a pull request and waits until it is merged before continuing. This is useful for orchestrating release workflows where one step creates a PR and subsequent steps need to wait for approval and merge.

## Features

- Monitors PR state using GitHub CLI (`gh`)
- Configurable timeout and polling interval
- Returns detailed outputs about merge status
- Includes comprehensive tests

## Usage

### As a Composite Action

```yaml
- name: Wait for PR merge
  uses: ./.github/actions/release/wait-for-pr-merge
  with:
    pr-url: "https://github.com/rstudio/rstudio-pro/pull/123"
    timeout-hours: 8
    poll-interval-minutes: 5
```

### As a Reusable Workflow

```yaml
jobs:
  wait-for-merge:
    uses: ./.github/workflows/release-wait-for-pr-merge.yml
    with:
      pr-url: "https://github.com/rstudio/rstudio-pro/pull/123"
      timeout-hours: 8
      poll-interval-minutes: 5
```

### Dry-Run Mode

Dry run mode is for compatibility. It does not make any difference in behavior for this action.

## Inputs

| Input                   | Required | Default        | Description                                                  |
| ----------------------- | -------- | -------------- | ------------------------------------------------------------ |
| `pr-url`                | No\*     | -              | Full PR URL (e.g., `https://github.com/owner/repo/pull/123`) |
| `timeout-hours`         | No       | `8`            | Maximum time to wait in hours                                |
| `poll-interval-minutes` | No       | `5`            | Time between status checks in minutes                        |
| `dry-run`               | No       | `false`        | Included for compatibility                                   |
| `github-token`          | No       | `github.token` | GitHub token with repo access                                |

## Outputs

| Output            | Description                                           |
| ----------------- | ----------------------------------------------------- |
| `merged`          | Whether the PR was merged (`true`/`false`)            |
| `timed-out`       | Whether the wait timed out (`true`/`false`)           |
| `pr-state`        | Final state of the PR (`merged`, `closed`, or `open`) |
| `elapsed-minutes` | Time elapsed waiting in minutes                       |

## Example Workflow: Chaining PRs

This example shows how to create multiple PRs and wait for them to be merged in sequence:

```yaml
name: Release - Update Multiple Repos

jobs:
  update-repo-a:
    runs-on: ubuntu-latest
    outputs:
      pr-url: ${{ steps.create-pr.outputs.pull-request-url }}
    steps:
      - name: Update repo A
        # ... update files ...

      - name: Create PR
        id: create-pr
        uses: peter-evans/create-pull-request@v8
        with:
          # ... PR configuration ...

  wait-for-repo-a:
    needs: update-repo-a
    uses: ./.github/workflows/release-wait-for-pr-merge.yml
    with:
      pr-url: ${{ needs.update-repo-a.outputs.pr-url }}
      timeout-hours: 8
      poll-interval-minutes: 5

  update-repo-b:
    needs: wait-for-repo-a
    runs-on: ubuntu-latest
    steps:
      - name: Update repo B
        # This only runs after repo A's PR is merged
        # ...
```

## Testing

The action includes comprehensive unit tests. Run them locally:

```bash
cd .github/actions/release/wait-for-pr-merge
pip install -r requirements.txt
pytest wait_for_pr_merge_test.py -v
```

## Exit Codes

- **0**: PR was successfully merged
- **1**: PR was closed without merging, timed out, or error occurred

## Notes

- The action uses the GitHub CLI (`gh`) which is pre-installed on GitHub Actions runners
- Polling is performed at the specified interval (default 5 minutes)
- The workflow will fail if the PR is closed without merging or if the timeout is reached
- The default timeout of 8 hours should be sufficient for most release workflows
