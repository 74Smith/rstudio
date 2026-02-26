#!/bin/bash
set -e

# Simple Databricks OAuth setup script for E2E testing
# Reads pre-configured OAuth integration values from 1Password and writes to databricks.conf

echo "============================================"
echo "  Databricks OAuth Setup Script"
echo "============================================"
echo ""

# Colors for output
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
RED='\033[0;31m'
NC='\033[0m' # No Color

print_status() {
    echo -e "${GREEN}✓${NC} $1"
}

print_error() {
    echo -e "${RED}✗${NC} $1"
}

# ==============================================================================
# STEP 1: Check Prerequisites
# ==============================================================================
echo "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"
echo "Step 1: Checking Prerequisites"
echo "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"

# Check 1Password CLI
if ! command -v op &> /dev/null; then
    print_error "1Password CLI not found"
    echo ""
    echo "Install it with:"
    echo "  macOS:  brew install --cask 1password-cli"
    echo "  Linux:  See https://1password.com/downloads/command-line/"
    exit 1
fi
print_status "1Password CLI installed"

# Check Docker
if ! docker ps &> /dev/null; then
    print_error "Docker is not running or not accessible"
    exit 1
fi
print_status "Docker is running"

echo ""

# ==============================================================================
# STEP 2: Find Workbench Container
# ==============================================================================
echo "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"
echo "Step 2: Finding Workbench Container"
echo "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"

CONTAINER_NAME=$(docker ps --format "{{.Names}}" | grep workbench | head -1)

if [ -z "$CONTAINER_NAME" ]; then
    print_error "No running workbench container found"
    echo "Make sure your devcontainer is running"
    exit 1
fi

print_status "Found container: $CONTAINER_NAME"
echo ""

# ==============================================================================
# STEP 3: Get Databricks OAuth Config from 1Password
# ==============================================================================
echo "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"
echo "Step 3: Reading Databricks OAuth Config from 1Password"
echo "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"

# Check if already signed in to 1Password
if ! op account list &> /dev/null; then
    print_error "Please sign in to 1Password first"
    echo ""
    echo "Run: eval \$(op signin)"
    exit 1
fi
print_status "1Password authenticated"

# Read values from 1Password
print_status "Reading OAuth integration values..."
ITEM_NAME="Databricks Dev/localhost OAuth Integration"
DATABRICKS_URL=$(op item get "$ITEM_NAME" --vault "IDE/Workbench-Automation" --fields url --reveal)
DATABRICKS_CLIENT_ID=$(op item get "$ITEM_NAME" --vault "IDE/Workbench-Automation" --fields client-id --reveal)

# Client secret is optional for Databricks (depends on OAuth type)
DATABRICKS_CLIENT_SECRET=$(op item get "$ITEM_NAME" --vault "IDE/Workbench-Automation" --fields client-secret --reveal 2>/dev/null || echo "")

if [ -z "$DATABRICKS_URL" ] || [ -z "$DATABRICKS_CLIENT_ID" ]; then
    print_error "Failed to read Databricks OAuth values from 1Password"
    exit 1
fi

print_status "Successfully read OAuth integration values"
echo ""

# ==============================================================================
# STEP 4: Create databricks.conf
# ==============================================================================
echo "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"
echo "Step 4: Creating databricks.conf"
echo "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"

# Extract workspace name from URL (e.g., "duloftf-sso" from "https://duloftf-sso.cloud.databricks.com")
WORKSPACE_NAME=$(echo "$DATABRICKS_URL" | sed -E 's|https?://([^.]+).*|\1|')

# Write databricks.conf to temp file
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

# Add blank line at end
echo "" >> /tmp/databricks.conf

print_status "Created /tmp/databricks.conf"

# Copy to container
print_status "Copying config to container..."
docker cp /tmp/databricks.conf $CONTAINER_NAME:/etc/rstudio/databricks.conf

# Clean up temp file
rm /tmp/databricks.conf

print_status "Configuration file installed"
echo ""

# ==============================================================================
# STEP 5: Configure RServer
# ==============================================================================
echo "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"
echo "Step 5: Configuring RServer"
echo "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"

# Add Databricks settings if not already present
if ! docker exec $CONTAINER_NAME grep -q "databricks-enabled" /etc/rstudio/rserver.conf 2>/dev/null; then
    docker exec $CONTAINER_NAME bash -c 'echo "" >> /etc/rstudio/rserver.conf'
    docker exec $CONTAINER_NAME bash -c 'echo "# Databricks managed credentials settings" >> /etc/rstudio/rserver.conf'
    docker exec $CONTAINER_NAME bash -c 'echo "databricks-enabled=1" >> /etc/rstudio/rserver.conf'
    print_status "Added Databricks settings to rserver.conf"
else
    print_status "Databricks already configured in rserver.conf"
fi

echo ""

# ==============================================================================
# STEP 6: Restart Services
# ==============================================================================
echo "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"
echo "Step 6: Restarting Services"
echo "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"

docker exec $CONTAINER_NAME supervisorctl restart all > /dev/null
sleep 3

# Check service status
WORKBENCH_STATUS=$(docker exec $CONTAINER_NAME supervisorctl status rstudio-workbench | awk '{print $2}')
LAUNCHER_STATUS=$(docker exec $CONTAINER_NAME supervisorctl status rstudio-launcher | awk '{print $2}')

if [[ "$WORKBENCH_STATUS" == "RUNNING" ]] && [[ "$LAUNCHER_STATUS" == "RUNNING" ]]; then
    print_status "All services running"
else
    print_error "Service startup failed. Check logs:"
    docker exec $CONTAINER_NAME supervisorctl status
    exit 1
fi

echo ""

# ==============================================================================
# STEP 7: Verify Setup
# ==============================================================================
echo "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"
echo "Step 7: Verifying Setup"
echo "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"

# Verify Databricks config
if docker exec $CONTAINER_NAME test -f /etc/rstudio/databricks.conf; then
    print_status "Databricks configuration exists"
else
    print_error "Databricks configuration not found"
fi

# Verify Workbench is accessible
if curl -s http://localhost:8787 > /dev/null; then
    print_status "Workbench is accessible at http://localhost:8787"
else
    print_error "Workbench is not accessible"
fi

echo ""
echo "============================================"
echo "  ✓ Setup Complete!"
echo "============================================"
echo ""
echo "Next steps:"
echo ""
echo "1. Open Workbench: http://localhost:8787"
echo ""
echo "2. Run Databricks tests:"
echo "   cd /workspace/e2e"
echo "   npm run test -- --grep \"@databricks\""
echo ""
