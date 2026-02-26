# Managed Credentials - CI/CD Setup Guide

Complete guide for running managed credentials E2E tests in GitHub Actions CI.

## Quick Start - Running Tests in CI

### Step 1: Add Tags to PR Description

Edit your PR description and add the test tags:

```markdown
@managedcredentials
@snowflake
@databricks
```

### Step 2: Push Changes

Push any change to files under `e2e/**` to trigger the workflow:

```bash
git add e2e/
git commit -m "Add managed credentials tests"
git push
```

The workflow automatically runs when you modify `e2e/**` files!

### Step 3: View Results

- **PR Comment:** Test results automatically posted to your PR
- **Logs:** View full logs in GitHub Actions workflow run
- **HTML Report:** Download `playwright-report` artifact from the workflow

---

## Required GitHub Secrets

**✨ NEW:** We now use **1Password GitHub Actions integration** to automatically load secrets from 1Password vault. No need to manually copy secrets to GitHub!

### One-Time Setup: 1Password Service Account

**Required Secret:**

| Secret Name | Description | How to Set Up |
|------------|-------------|---------------|
| `OP_SERVICE_ACCOUNT_TOKEN` | 1Password service account token for CI | Contact 1Password admin (see below) |

**Setup Instructions:**

1. **Request 1Password Service Account** (one-time, done by 1Password admin):
   - Go to 1Password admin console
   - Create a new **Service Account** named `GitHub Actions - rstudio-pro`
   - Grant **read-only** access to vault: `IDE/Workbench-Automation`
   - Copy the service account token (shown only once!)

2. **Add Service Account Token to GitHub:**
   - Navigate to: `Settings → Secrets and variables → Actions`
   - Click **New repository secret**
   - Name: `OP_SERVICE_ACCOUNT_TOKEN`
   - Value: Paste the service account token
   - Click **Add secret**

That's it! The workflow automatically loads all test credentials from 1Password.

### Secrets Loaded Automatically from 1Password

The GitHub Actions workflow automatically reads these secrets from the `IDE/Workbench-Automation` vault:

**Databricks:**
- OAuth integration URL and client ID
- Service account email/password (for Okta SSO)
- Service account OTP secret (for 2FA)

**Snowflake:**
- OAuth integration account, client ID, client secret
- Test user username and password

**Benefits:**
- ✅ No manual secret copying
- ✅ Automatic sync when secrets rotate
- ✅ Single source of truth (1Password)
- ✅ Automatic log masking
- ✅ Read-only access (service account can't modify secrets)

---

## How the 1Password Integration Works

The workflow uses the [`1password/load-secrets-action`](https://github.com/1password/load-secrets-action) to:

1. Authenticate with 1Password using service account token
2. Load secrets from specified vault items using `op://` references
3. Export secrets as environment variables for subsequent steps
4. Automatically mask sensitive values in logs

Example from workflow:
```yaml
- name: Load secrets from 1Password
  uses: 1password/load-secrets-action@v2
  with:
    export-env: true
  env:
    OP_SERVICE_ACCOUNT_TOKEN: ${{ secrets.OP_SERVICE_ACCOUNT_TOKEN }}
    DATABRICKS_URL: op://IDE/Workbench-Automation/Databricks Dev-localhost OAuth Integration/url
    SNOWFLAKE_ACCOUNT: op://IDE/Workbench-Automation/Snowflake Dev OAuth Integration/account
```

---

## Troubleshooting

### "OP_SERVICE_ACCOUNT_TOKEN not found"

The service account token hasn't been added to GitHub Secrets. Follow the setup instructions above.

### "Permission denied" errors from 1Password

The service account doesn't have access to the `IDE/Workbench-Automation` vault. Contact your 1Password admin to grant access.

### Tests fail with "Missing environment variables"

The 1Password item names or field names in the workflow don't match your vault structure. Verify the item names in 1Password match the workflow configuration
```

**Get test user credentials from 1Password:**
```bash
eval $(op signin)

# Snowflake test password
op item get "Workbench Snowflake SVC_WORKBENCH_TEST_USER" --vault "IDE/Workbench-Automation" --fields password --reveal
```

---

## How CI Works

### Workflow: `.github/workflows/pwb-pr-automation.yml`

**Triggers on:**
- Pull requests that modify `e2e/**` paths
- Manual workflow dispatch

**Tag Parsing:**
- Reads tags from your PR description (lines starting with `@`)
- Converts to Playwright grep pattern: `(@managedcredentials|@snowflake)`
- If no tags: runs ALL tests

**Workflow Steps:**
1. Parse PR tags
2. Wait for Jenkins PR build (installer ready)
3. Download PR build
4. Build and start Workbench PR Docker
5. **Setup Databricks OAuth** (if `@databricks` or `@managedcredentials` tag)
6. **Setup Snowflake OAuth** (if `@snowflake` or `@managedcredentials` tag)
7. Run Playwright tests with tag filtering
8. Post results to PR

---

## CI Setup Details

### Snowflake OAuth Setup (Lines 293-324)

```yaml
- name: Setup Managed Credentials - Configure Snowflake OAuth
  if: contains(needs.parse-tags.outputs.tags, 'managedcredentials') || contains(needs.parse-tags.outputs.tags, 'snowflake')
  env:
    SNOWFLAKE_ACCOUNT: ${{ secrets.SNOWFLAKE_ACCOUNT }}
    SNOWFLAKE_CLIENT_ID: ${{ secrets.SNOWFLAKE_CLIENT_ID }}
    SNOWFLAKE_CLIENT_SECRET: ${{ secrets.SNOWFLAKE_CLIENT_SECRET }}
  run: |
    # Create snowflake.conf with OAuth integration values
    cat > /tmp/snowflake.conf << EOF
    [$SNOWFLAKE_ACCOUNT]
    client-id = $SNOWFLAKE_CLIENT_ID
    client-secret = $SNOWFLAKE_CLIENT_SECRET
    account = $SNOWFLAKE_ACCOUNT

    EOF

    # Copy to workbench container
    docker cp /tmp/snowflake.conf workbench-pr-workbench-1:/etc/rstudio/snowflake.conf

    # Add managed credentials settings to rserver.conf
    docker exec workbench-pr-workbench-1 bash -c 'cat >> /etc/rstudio/rserver.conf << "EOF"

    # Managed credentials settings
    allow-refresh-snowflake-roles=1
    EOF'

    # Restart services
    docker exec workbench-pr-workbench-1 rstudio-server restart

    # Clean up
    rm /tmp/snowflake.conf
```

**What it does:**
- Reads Snowflake OAuth integration values from GitHub Secrets
- Creates `/etc/rstudio/snowflake.conf`
- Enables managed credentials in `rserver.conf`
- Restarts Workbench
- Cleans up sensitive files

### Databricks OAuth Setup (Lines 134-165)

```yaml
- name: Setup Managed Credentials - Configure Databricks OAuth
  if: contains(needs.parse-tags.outputs.tags, 'managedcredentials') || contains(needs.parse-tags.outputs.tags, 'databricks')
  env:
    DATABRICKS_URL: ${{ secrets.DATABRICKS_URL }}
    DATABRICKS_CLIENT_ID: ${{ secrets.DATABRICKS_CLIENT_ID }}
    DATABRICKS_CLIENT_SECRET: ${{ secrets.DATABRICKS_CLIENT_SECRET }}
  run: |
    # Extract workspace name from URL
    WORKSPACE_NAME=$(echo "$DATABRICKS_URL" | sed -E 's|https?://([^.]+).*|\1|')

    # Create databricks.conf with OAuth integration values
    cat > /tmp/databricks.conf << EOF
    [$WORKSPACE_NAME]
    name = Databricks Dev Workspace
    url = $DATABRICKS_URL
    client-id = $DATABRICKS_CLIENT_ID
    client-secret = $DATABRICKS_CLIENT_SECRET

    EOF

    # Copy to workbench container
    docker cp /tmp/databricks.conf workbench-pr-workbench-1:/etc/rstudio/databricks.conf

    # Enable Databricks in rserver.conf
    docker exec workbench-pr-workbench-1 bash -c 'echo "databricks-enabled=1" >> /etc/rstudio/rserver.conf'

    # Restart services
    docker exec workbench-pr-workbench-1 rstudio-server restart

    # Clean up
    rm /tmp/databricks.conf
```

**What it does:**
- Reads Databricks OAuth integration values from GitHub Secrets
- Extracts workspace name from the Databricks URL
- Creates `/etc/rstudio/databricks.conf`
- Enables Databricks in `rserver.conf`
- Restarts Workbench
- Cleans up sensitive files

---

## Test Tag Reference

### Available Tags

| Tag | Description | What Tests Run |
|-----|-------------|----------------|
| `@managedcredentials` | All managed credentials tests | Snowflake + Databricks tests |
| `@snowflake` | Snowflake OAuth tests only | Full Snowflake OAuth flow |
| `@databricks` | Databricks OAuth tests only | Full Databricks OAuth flow |
| `@smoke` | Smoke tests only | Quick validation tests |

### Tag Combinations

**Run only Snowflake:**
```markdown
@snowflake
```

**Run only Databricks:**
```markdown
@databricks
```

**Run all managed credentials:**
```markdown
@managedcredentials
```

**Run both Snowflake and Databricks:**
```markdown
@snowflake
@databricks
```

**Run ALL tests (no tags):**
```markdown
(Leave tags out of PR description)
```

---

## Troubleshooting CI Failures

### "SNOWFLAKE_ACCOUNT not set" Error

**Cause:** GitHub Secrets not configured

**Fix:** Add `SNOWFLAKE_ACCOUNT`, `SNOWFLAKE_CLIENT_ID`, and `SNOWFLAKE_CLIENT_SECRET` secrets (see above)

### "Secrets detected" - detect-secrets Job Failed

**Cause:** Test credentials flagged as potential secrets

**Fix:** Update `.secrets.baseline`:
```bash
cd /Users/azatorshkoeva/Repos/rstudio-pro
detect-secrets scan --baseline git_hooks/secrets/.secrets.baseline --update
git add git_hooks/secrets/.secrets.baseline
git commit -m "Update secrets baseline"
```

### No Tests Run

**Cause:** Tags not in PR description, or wrong tag format

**Fix:** Add tags to PR description (lines starting with `@`):
```markdown
@managedcredentials
@snowflake
```

### Playwright Tests Timeout

**Cause:** Services not ready, or tests taking too long

**Check:**
- Workbench startup logs in CI
- Service health checks passing
- Test timeout configuration (`playwright.config.ts`)

---

## Test Results

### PR Comment Format

After tests complete, a comment is posted to your PR:

```markdown
✅ All E2E tests passed! 🎉

**E2E Test Results**
| ✅ Passed | ❌ Failed | ⚠️ Skipped |
| :---: | :---: | :---: |
| 5 | 0 | 2 |

📊 **View Full HTML Report** - Download the `playwright-report` artifact and open `index.html`

---
Last updated: abc123def • Workflow run #42
```

### Downloading HTML Report

1. Go to the workflow run in GitHub Actions
2. Scroll to **Artifacts** section
3. Download `playwright-report`
4. Extract and open `index.html` in browser

---

## Adding New Managed Credentials Tests

### 1. Write the Test

Create test file in `e2e/tests/` with appropriate tags:

```typescript
import { test, expect } from '@playwright/test';

test('My new managed credentials test @managedcredentials @snowflake', async ({ page }) => {
  // Test implementation
});
```

### 2. Test Locally

```bash
cd e2e
./scripts/setup-snowflake.sh  # One-time OAuth setup

# One-time credentials setup (if not already done)
cp .env.example .env
# Edit .env and add password from 1Password

# Run tests (credentials loaded from .env automatically)
npm run test -- my-new-test.test.ts
```

### 3. Push and Tag

```bash
git add e2e/tests/my-new-test.test.ts
git commit -m "Add new managed credentials test"
git push
```

Add `@managedcredentials` to your PR description.

### 4. CI Runs Automatically

The workflow will:
- Detect the tag
- Set up Snowflake OAuth
- Run your new test
- Report results

---

## Additional Resources

- **[MANAGED_CREDENTIALS_LOCAL_SETUP.md](./MANAGED_CREDENTIALS_LOCAL_SETUP.md)** - Local development setup
