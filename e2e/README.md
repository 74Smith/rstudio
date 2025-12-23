# Workbench E2E Tests

End-to-end tests for Posit Workbench using Playwright.

## Test Tags

Tests are organized using tags to allow selective execution:

- `@smoke` - Quick smoke tests (default, always runs)
- `@homepage` - Homepage tests
- `@rstudio` - RStudio Pro tests
- `@vscode` - VS Code tests
- `@positron` - Positron tests
- `@jupyterlab` - JupyterLab tests

## Running Tests Locally

### Prerequisites

```bash
# Install dependencies
npm ci

# Install Playwright browsers
npx playwright install --with-deps
```

### Run All Tests

```bash
npm run test
```

### Run Specific Tags

```bash
# Run smoke tests only
npm run test -- --grep @smoke

# Run homepage tests
npm run test -- --grep @homepage

# Run RStudio tests
npm run test -- --grep @rstudio

# Run multiple tags
npm run test -- --grep "(@smoke|@rstudio)"
```

### Run Single Test File

```bash
npx playwright test tests/rstudio_session.test.ts
```

### Debug Mode

```bash
npx playwright test --debug
```

## Running Tests in PR

When you open a pull request, tests run automatically based on tags in your PR description.

### Usage

Add tags anywhere in your PR description:

```markdown
## Changes
- Fixed RStudio session bug

@:rstudio
```

### Multiple Tags

Combine multiple tags to run different test suites:

```markdown
@:rstudio @:vscode @:positron
```

This will run tests tagged with `@smoke`, `@rstudio`, `@vscode`, and `@positron`.

### Run All Tests

To run the complete test suite:

```markdown
@:all
```

### Default Behavior

- **No tags**: Runs `@smoke` tests only
- **Any tags**: Runs `@smoke` + your specified tags
- **`@:all`**: Runs all tests without filtering

### Important Notes

1. Tags must be in the **PR description**, not in comments
2. Tags are parsed when the workflow starts
3. If you change tags, push a new commit or restart the workflow
4. A bot will comment on your PR showing which tests will run

## Test Structure

```
e2e/
├── actions/           # Reusable test actions
│   ├── userCreation.ts
│   ├── login.actions.ts
│   └── homepage.actions.ts
├── pages/            # Page object models
│   ├── Homepage.ts
│   ├── IDEBase.ts
│   └── ConsolePane.ts
├── tests/            # Test files
│   ├── login.test.ts
│   ├── homepage.test.ts
│   ├── rstudio_session.test.ts
│   ├── vscode_session.test.ts
│   ├── positron_session.test.ts
│   └── jupyterlab_session.test.ts
└── playwright.config.ts
```

## Writing Tests

### Basic Test Template

```typescript
import { test, expect } from '@playwright/test';
import { createUser, deleteUser, User } from '../actions/userCreation';
import { performLogin } from '../actions/login.actions';

test.describe('My Test Suite', () => {
  let user: User;

  test.afterEach(async () => {
    if (user) {
      await deleteUser(user);
    }
  });

  test('My test @smoke @rstudio', async ({ page }) => {
    user = await createUser();
    await performLogin(page, user.username, user.password);
    
    // Your test code here
  });
});
```

### Test Tags

Add tags to test names to enable selective execution:

```typescript
test('Login to Workbench @smoke', async ({ page }) => {
  // This test will run with @smoke tag
});

test('Create RStudio project @rstudio', async ({ page }) => {
  // This test will run with @rstudio tag
});
```

## Configuration

### Environment Variables

- `WORKBENCH_URL` - Workbench server URL (default: `http://localhost:8787`)
- `USE_WORKBENCH_CONTAINER` - Whether tests run against a Docker container
- `WORKBENCH_CONTAINER` - Docker container name for executing commands
- `TEST_TAG` - Tag filter for test execution

### Playwright Config

Configuration is in `playwright.config.ts`. Key settings:

- **Timeout**: 30 seconds per test
- **Retries**: 0 (no retries)
- **Workers**: 1 (serial execution)
- **Browsers**: Chromium only

## Viewing Test Results

### HTML Report

After tests run:

```bash
npx playwright show-report
```

### CI Reports

In GitHub Actions, test reports are uploaded as artifacts. Download from the workflow run page.

## Troubleshooting

### Tests Failing Locally

1. Ensure Workbench is running at `http://localhost:8787`
2. Check that you have the correct environment variables set
3. Verify browsers are installed: `npx playwright install`

### User Creation Errors

If tests fail with user creation errors:

1. Check that the Docker container is running
2. Verify `WORKBENCH_CONTAINER` environment variable is set correctly
3. Ensure you have sudo permissions in the container

### Timeouts

If tests timeout:

1. Increase timeout in `playwright.config.ts`
2. Check Workbench logs for errors
3. Verify network connectivity to Workbench

## Contributing

When adding new tests:

1. Use appropriate tags (`@smoke`, `@rstudio`, etc.)
2. Clean up users in `afterEach` hooks
3. Use page object models for UI interactions
4. Follow existing test patterns and naming conventions
5. Ensure tests pass locally before pushing
