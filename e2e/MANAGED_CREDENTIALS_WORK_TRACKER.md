# Managed Credentials E2E Tests - Work Tracker

## Overview
Implementing E2E tests for Workbench managed credentials (Snowflake & Databricks) using real OAuth integrations instead of mocks.

**Approach:** Read pre-configured OAuth integration values from 1Password → Write to config files → Use GitHub Secrets for CI

---

## ✅ Completed Tasks

### Snowflake OAuth Integration
- [x] Created `e2e/scripts/setup-snowflake.sh` for local development
- [x] Updated `.github/workflows/pwb-pr-automation.yml` to use GitHub Secrets approach
- [x] Removed old Python script approach (`configure-snowflake.py`)
- [x] Added GitHub Secrets to repository:
  - `SNOWFLAKE_ACCOUNT`
  - `SNOWFLAKE_CLIENT_ID`
  - `SNOWFLAKE_CLIENT_SECRET`
- [x] Created `.env.example` for test credentials
- [x] Fixed Playwright config to use `localhost` instead of `127.0.0.1` (redirect URI fix)
- [x] Created `e2e/MANAGED_CREDENTIALS_LOCAL_SETUP.md`
- [x] Created `e2e/MANAGED_CREDENTIALS_CI_SETUP.md`
- [x] Snowflake OAuth flow works locally ✅
- [x] CI workflow runs Snowflake setup step successfully

### Databricks OAuth Integration
- [x] Created `e2e/scripts/setup-databricks.sh` for local development
- [x] Updated `.github/workflows/pwb-pr-automation.yml` to use GitHub Secrets approach
- [x] Removed complex mock OAuth setup (nginx, mkcert, HTTPS proxy)
- [x] Added Databricks OAuth locators to `managed_credentials.page.ts`
- [x] Updated `rstudio_databricks.test.ts` to use real OAuth
- [x] Databricks OAuth flow works locally ✅

### Cleanup
- [x] Removed mock OAuth providers startup from CI
- [x] Removed `pwb-test-network` references (no longer needed)
- [x] Removed unused imports from test files (`import { sign } from 'crypto';`)
- [x] Updated `.env.example` with Databricks credentials
- [x] Updated all documentation files for Databricks
- [x] Removed `e2e/scripts/snowflake/` directory (old Python approach causing Snyk security issues)
- [x] Removed `e2e/test-data/` directory (unused Python test scripts)
- [x] Removed `e2e/scripts/setup-managed-credentials.sh` (obsolete)
- [x] Removed `.devcontainer/containers/mock-oauth-provider/` directory
- [x] Fixed Snyk Code Scan failures (removed files with security vulnerabilities)

---

## 🔄 In Progress

### GitHub Secrets - Remaining Tasks
- [x] Add Snowflake OAuth Secrets:
  - `SNOWFLAKE_ACCOUNT` ✅
  - `SNOWFLAKE_CLIENT_ID` ✅
  - `SNOWFLAKE_CLIENT_SECRET` ✅
- [ ] **Add Snowflake Test User Credentials:**
  - `SNOWFLAKE_TEST_USERNAME` = `SVC_WORKBENCH_TEST_USER`
  - `SNOWFLAKE_TEST_PASSWORD` = (from 1Password: "Workbench Snowflake SVC_WORKBENCH_TEST_USER") <!-- pragma: allowlist secret -->
- [x] Add Databricks OAuth Secrets:
  - `DATABRICKS_URL` ✅
  - `DATABRICKS_CLIENT_ID` ✅
  - `DATABRICKS_CLIENT_SECRET` - Not needed (PKCE)
- [ ] **Add Databricks Test User Credentials:**
  - `DATABRICKS_TEST_USERNAME` = TBD
  - `DATABRICKS_TEST_PASSWORD` = TBD

### Test Completion
- [ ] Complete Databricks E2E test (currently stops after verifying OAuth page)

### Snowflake - Known Issues
- [ ] **BLOCKER:** Snowflake test user role blocked by OAuth integration
  - Error: "The role requested has been explicitly blocked for use with this application"
  - User: `SVC_WORKBENCH_TEST_USER`
  - Waiting on Snowflake admin to fix `BLOCKED_ROLES_LIST` for dev OAuth integration
  - See Slack message sent to Snowflake team

---

## 📝 TODO - Documentation Updates

### Update Documentation Files
- [x] Update `e2e/MANAGED_CREDENTIALS_LOCAL_SETUP.md`:
  - Add Databricks local setup instructions
  - Update "What Gets Set Up" section
  - Fix localhost references (was 127.0.0.1)
- [x] Update `e2e/MANAGED_CREDENTIALS_CI_SETUP.md`:
  - Add Databricks GitHub Secrets documentation
  - Update workflow step documentation
  - Remove mock OAuth references

### Optional Cleanup
- [x] ~~Consider removing `e2e/scripts/snowflake/` directory (old Python approach)~~ ✅ Removed
- [x] ~~Consider removing `.devcontainer/containers/mock-oauth-provider/` if not used elsewhere~~ ✅ Removed

---

## 🧹 Code Cleanup - COMPLETED ✅

### Remove Old/Unused Files
- [x] ~~Review and potentially delete:~~ ✅ **All completed**
  - [x] `e2e/scripts/snowflake/configure-snowflake.py` (replaced with bash script) - **DELETED**
  - [x] `e2e/scripts/snowflake/` directory (entire directory removed) - **DELETED**
  - [x] `.devcontainer/containers/mock-oauth-provider/` (not needed by any tests) - **DELETED**
  - [x] `e2e/test-data/` directory (unused Python test scripts) - **DELETED**
  - [x] `e2e/scripts/setup-managed-credentials.sh` (obsolete) - **DELETED**
  - [x] Removed test data copy step from CI workflow - **FIXED**

**Result:** Fixed Jenkins Snyk Code Scan failures by removing files with security vulnerabilities:
- [MEDIUM] Path Traversal in `configure-snowflake.py` - ✅ Resolved
- [HIGH] SSL Verification Bypass in `get_workbench_credentials.py` - ✅ Resolved

### Update Test Files
- [x] Review `e2e/tests/rstudio_databricks.test.ts`:
  - Updated to use real Databricks OAuth
  - Follows pattern from `rstudio_snowflake.test.ts`
  - Stops after verifying OAuth page (waiting for test credentials)
- [x] Remove unused imports from test files

---

## 🎯 Definition of Done

This work is complete when:

1. **Snowflake:**
   - [x] OAuth setup works locally
   - [x] OAuth setup works in CI
   - [ ] E2E test passes locally (blocked by role issue)
   - [ ] E2E test passes in CI (blocked by role issue)

2. **Databricks:**
   - [x] OAuth setup works locally
   - [x] OAuth setup works in CI
   - [ ] E2E test passes locally (waiting for test credentials)
   - [ ] E2E test passes in CI (waiting for test credentials)

3. **Cleanup:**
   - [x] Mock OAuth infrastructure removed from CI
   - [x] Unused imports removed from test files
   - [x] Documentation updated
   - [x] No references to mocks in active tests
   - [x] Old Python scripts removed ✅
   - [x] Snyk security vulnerabilities resolved ✅

4. **Documentation:**
   - [x] Local setup guide complete
   - [x] CI setup guide complete
   - [x] Both guides updated for Databricks

---

## 📌 Important Notes

### 1Password Items Used
- **Snowflake:** "Snowflake Dev/localhost OAuth Integration" in `IDE/Workbench-Automation` vault
  - Fields: `account`, `client-id`, `client-secret`
- **Databricks:** "Databricks Dev/localhost OAuth Integration" in `IDE/Workbench-Automation` vault
  - Fields: `url`, `client-id`, `client-secret`

### GitHub Secrets Required
**Snowflake:**
- `SNOWFLAKE_ACCOUNT` = `duloftf-posit-software-pbc-dev`
- `SNOWFLAKE_CLIENT_ID` = (from 1Password)
- `SNOWFLAKE_CLIENT_SECRET` = (from 1Password)

**Databricks:**
- `DATABRICKS_URL` = (from 1Password)
- `DATABRICKS_CLIENT_ID` = (from 1Password)
- `DATABRICKS_CLIENT_SECRET` = (from 1Password) - **Optional for PKCE flows**

### Test Credentials
**Snowflake:** `SVC_WORKBENCH_TEST_USER` (password in 1Password: "Workbench Snowflake SVC_WORKBENCH_TEST_USER") <!-- pragma: allowlist secret -->

**Databricks:** TBD (determine if separate test credentials needed)

---

## 🚧 Current Blockers

1. **Snowflake role permissions:** Test user's roles are blocked by OAuth integration. Waiting on admin to update `BLOCKED_ROLES_LIST`.

## ✅ Resolved Issues

1. **Snyk Code Scan failures (2026-02-11):** ✅ **RESOLVED**
   - Deleted `e2e/scripts/snowflake/` directory containing Python scripts with security vulnerabilities
   - Deleted `e2e/test-data/` directory with unused Python test scripts
   - Removed test data copy step from CI workflow
   - Jenkins snyk-code-scan job should now pass

2. **Hardcoded password in test file (2026-02-11):** ✅ **RESOLVED**
   - Removed hardcoded Snowflake password from `rstudio_snowflake.test.ts` line 41
   - Now requires environment variables: `SNOWFLAKE_USERNAME` and `SNOWFLAKE_PASSWORD`
   - Test will fail with clear error if credentials not provided

3. **CI redirect URI mismatch (2026-02-11):** ✅ **RESOLVED**
   - Changed CI `WORKBENCH_URL` from `127.0.0.1:8787` to `localhost:8787`
   - Matches Snowflake OAuth integration's registered redirect URI

4. **Missing test credentials in CI (2026-02-11):** ✅ **RESOLVED**
   - Added test credential environment variables to CI workflow
   - Requires new GitHub Secrets: `SNOWFLAKE_TEST_USERNAME`, `SNOWFLAKE_TEST_PASSWORD` <!-- pragma: allowlist secret -->

---

## 📅 Timeline

- **Started:** 2026-02-10
- **Snowflake completed (local):** 2026-02-10
- **Databricks setup created:** 2026-02-11
- **Mock OAuth cleanup:** 2026-02-11
- **Snyk security issues fixed:** 2026-02-11
- **Target completion:** TBD (blocked by Snowflake role issue)

---

## 🔗 Related Resources

- **GitHub Issue (Databricks):** [To be created]
- **Slack Thread (Snowflake):** Posit Snowflake team
- **Documentation:** https://connect.posit.it/pwb-dev-ctl/commands/configure.html
- **PR:** [Current branch: `aza/managed-credentials-e2e-tests`]
