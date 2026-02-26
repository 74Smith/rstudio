# Managed Credentials - Local Development Setup

Complete guide for setting up and running managed credentials E2E tests on your local machine.

## Quick Start

### Prerequisites

- Docker Desktop running
- VS Code with Dev Containers extension
- 1Password CLI installed
- Access to 1Password vault: `IDE/Workbench-Automation`

### One-Command Setup

**Snowflake:**
```bash
# 1. Sign in to 1Password
eval $(op signin)

# 2. Run the setup script
cd e2e
./scripts/setup-snowflake.sh
```

That's it! The script automatically:
- ✅ Reads Snowflake OAuth integration from 1Password
- ✅ Creates `/etc/rstudio/snowflake.conf`
- ✅ Configures RServer
- ✅ Restarts services

**Databricks:**
```bash
# 1. Sign in to 1Password (if not already)
eval $(op signin)

# 2. Run the setup script
cd e2e
./scripts/setup-databricks.sh
```

The Databricks script automatically:
- ✅ Reads Databricks OAuth integration from 1Password
- ✅ Creates `/etc/rstudio/databricks.conf`
- ✅ Configures RServer
- ✅ Restarts services

---

## Running Tests

### Method 1: 1Password CLI (Recommended) ⭐

No setup required! Credentials are loaded directly from 1Password:

```bash
cd /workspace/e2e

# Sign in to 1Password (if not already)
eval $(op signin)

# Run tests with 1Password CLI
npm run test:op -- rstudio_snowflake.test.ts
npm run test:op -- rstudio_databricks.test.ts

# Or with tags
npm run test:op -- --grep "@snowflake"
npm run test:op -- --grep "@databricks"
```

**Benefits:**
- ✅ No manual credential copying
- ✅ Always uses latest credentials from 1Password
- ✅ More secure (credentials never written to disk)

### Method 2: .env File (Alternative)

If you prefer a traditional `.env` file:

```bash
cd /workspace/e2e

# Copy the example file
cp .env.example .env

# Get credentials from 1Password
op item get "Workbench Snowflake SVC_WORKBENCH_TEST_USER" \
  --vault IDE/Workbench-Automation \
  --fields 'DEV Password'

# Edit .env and paste the password
# Then run tests normally
npm run test -- rstudio_snowflake.test.ts
```

**Note:** The `.env` file is ignored by git.

### Run All Managed Credentials Tests

```bash
npm run test -- --grep "@managedcredentials"
```

---

## What Gets Set Up

### Snowflake OAuth
- **Configuration:** `/etc/rstudio/snowflake.conf`
- **Account:** `duloftf-posit-software-pbc-dev`
- **OAuth Integration:** Pre-configured integration from 1Password
- **Full OAuth Flow:** ✅ Works (uses real Snowflake OAuth)

### Databricks OAuth
- **Configuration:** `/etc/rstudio/databricks.conf`
- **Workspace:** Extracted from Databricks URL in 1Password
- **OAuth Integration:** Pre-configured integration from 1Password
- **Full OAuth Flow:** ✅ Works (uses real Databricks OAuth)

---

## Troubleshooting

### Snowflake OAuth Error: "client integration not found"

**Cause:** OAuth integration values changed or are incorrect

**Fix:**
```bash
# Reconfigure Snowflake OAuth
cd e2e
./scripts/setup-snowflake.sh
```

### Databricks OAuth Error

**Cause:** OAuth integration values changed or are incorrect

**Fix:**
```bash
# Reconfigure Databricks OAuth
cd e2e
./scripts/setup-databricks.sh
```

### Services Not Running

**Check status:**
```bash
docker exec workbench-jammy-arm64 supervisorctl status
```

**Restart services:**
```bash
docker exec workbench-jammy-arm64 supervisorctl restart all
```

### Workbench Not Accessible (404 errors)

```bash
# Check if rstudio-workbench is running
docker exec workbench-jammy-arm64 supervisorctl status rstudio-workbench

# If EXITED, restart it
docker exec workbench-jammy-arm64 supervisorctl restart rstudio-workbench

# Wait a few seconds, then verify
curl http://localhost:8787
```

### 1Password CLI Not Working

**Install 1Password CLI:**

**macOS:**
```bash
brew install --cask 1password-cli
```

**Linux:**
```bash
curl -sS https://downloads.1password.com/linux/keys/1password.asc | \
  sudo gpg --dearmor --output /usr/share/keyrings/1password-archive-keyring.gpg
echo "deb [arch=$(dpkg --print-architecture) signed-by=/usr/share/keyrings/1password-archive-keyring.gpg] https://downloads.1password.com/linux/debian/$(dpkg --print-architecture) stable main" | \
  sudo tee /etc/apt/sources.list.d/1password.list
sudo apt update && sudo apt install 1password-cli
```

**Sign in:**
```bash
eval $(op signin)
```

---

## Manual Setup (If Script Fails)

### Configure Snowflake Manually

```bash
# 1. Get values from 1Password
eval $(op signin)
ITEM_NAME="Snowflake Dev/localhost OAuth Integration"
SNOWFLAKE_ACCOUNT=$(op item get "$ITEM_NAME" --vault "IDE/Workbench-Automation" --fields account --reveal)
SNOWFLAKE_CLIENT_ID=$(op item get "$ITEM_NAME" --vault "IDE/Workbench-Automation" --fields client-id --reveal)
SNOWFLAKE_CLIENT_SECRET=$(op item get "$ITEM_NAME" --vault "IDE/Workbench-Automation" --fields client-secret --reveal)

# 2. Create snowflake.conf
cat > /tmp/snowflake.conf << EOF
[$SNOWFLAKE_ACCOUNT]
client-id = $SNOWFLAKE_CLIENT_ID
client-secret = $SNOWFLAKE_CLIENT_SECRET
account = $SNOWFLAKE_ACCOUNT

EOF

# 3. Copy to container
CONTAINER=$(docker ps --format "{{.Names}}" | grep workbench | head -1)
docker cp /tmp/snowflake.conf $CONTAINER:/etc/rstudio/snowflake.conf

# 4. Configure rserver.conf
docker exec $CONTAINER bash -c 'echo "" >> /etc/rstudio/rserver.conf'
docker exec $CONTAINER bash -c 'echo "# Managed credentials settings" >> /etc/rstudio/rserver.conf'
docker exec $CONTAINER bash -c 'echo "allow-refresh-snowflake-roles=1" >> /etc/rstudio/rserver.conf'

# 5. Restart services
docker exec $CONTAINER supervisorctl restart all

# 6. Clean up
rm /tmp/snowflake.conf
```

### Configure Databricks Manually

```bash
# 1. Get values from 1Password
eval $(op signin)
ITEM_NAME="Databricks Dev/localhost OAuth Integration"
DATABRICKS_URL=$(op item get "$ITEM_NAME" --vault "IDE/Workbench-Automation" --fields url --reveal)
DATABRICKS_CLIENT_ID=$(op item get "$ITEM_NAME" --vault "IDE/Workbench-Automation" --fields client-id --reveal)
DATABRICKS_CLIENT_SECRET=$(op item get "$ITEM_NAME" --vault "IDE/Workbench-Automation" --fields client-secret --reveal 2>/dev/null || echo "")

# 2. Extract workspace name from URL
WORKSPACE_NAME=$(echo "$DATABRICKS_URL" | sed -E 's|https?://([^.]+).*|\1|')

# 3. Create databricks.conf
cat > /tmp/databricks.conf << EOF
[$WORKSPACE_NAME]
name = Databricks Dev Workspace
url = $DATABRICKS_URL
client-id = $DATABRICKS_CLIENT_ID
EOF

# Add client-secret if it exists
if [ -n "$DATABRICKS_CLIENT_SECRET" ]; then
    echo "client-secret = $DATABRICKS_CLIENT_SECRET" >> /tmp/databricks.conf
fi

# 4. Copy to container
CONTAINER=$(docker ps --format "{{.Names}}" | grep workbench | head -1)
docker cp /tmp/databricks.conf $CONTAINER:/etc/rstudio/databricks.conf

# 5. Configure rserver.conf
docker exec $CONTAINER bash -c 'echo "databricks-enabled=1" >> /etc/rstudio/rserver.conf'

# 6. Restart services
docker exec $CONTAINER supervisorctl restart all

# 7. Clean up
rm /tmp/databricks.conf
```

---

## Understanding What Works Locally

### ✅ Full OAuth Flow (Snowflake)
- Real Snowflake OAuth servers
- Full authentication with username/password
- Token exchange and session creation
- All E2E tests work

### ✅ Full OAuth Flow (Databricks)
- Real Databricks OAuth servers
- Full authentication with username/password
- Token exchange and session creation
- All E2E tests work

---

## Additional Resources

- **[MANAGED_CREDENTIALS_CI_SETUP.md](./MANAGED_CREDENTIALS_CI_SETUP.md)** - CI/CD configuration guide
