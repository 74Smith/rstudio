#!/bin/bash
#
# Bootstrap Validation Script for Authentik
# This script checks if the workbench blueprint was applied successfully
# and verifies that all required resources were created.
#

set -e

echo "========================================"
echo "Authentik Bootstrap Validation"
echo "========================================"
echo ""

# Wait for services to be healthy
echo "⏳ Waiting for services to be healthy..."
timeout=60
elapsed=0
while [ $elapsed -lt $timeout ]; do
    if docker ps | grep -q "healthy"; then
        # Check for auth-server containers using a flexible pattern that matches both Docker Compose and Dev Container naming
        server_healthy=$(docker ps | grep -E ".*auth-server.*" | grep -c "healthy" || true)

        if [ "$server_healthy" -ge "1" ]; then
            echo "✅ All services are healthy"
            break
        fi
    fi
    sleep 2
    elapsed=$((elapsed + 2))
done

if [ $elapsed -ge $timeout ]; then
    echo "❌ ERROR: Services did not become healthy within ${timeout}s"
    docker ps
    exit 1
fi

# Determine PostgreSQL container name (used throughout the script)
PG_CONTAINER=$(docker ps --format '{{.Names}}' | grep -E ".*auth-postgresql.*" | head -n 1)
if [ -z "$PG_CONTAINER" ]; then
    echo "❌ ERROR: Could not find PostgreSQL container"
    exit 1
fi
echo "📋 Using PostgreSQL container: $PG_CONTAINER"

# Determine Worker container name (used for log extraction)
WORKER_CONTAINER=$(docker ps --format '{{.Names}}' | grep -E ".*auth-worker.*" | head -n 1)
if [ -z "$WORKER_CONTAINER" ]; then
    echo "❌ ERROR: Could not find Worker container"
    exit 1
fi
echo "📋 Using Worker container: $WORKER_CONTAINER"

echo ""

# Check blueprint status
echo "🔍 Checking workbench blueprint status..."
workbench_blueprint_status=$(docker exec "$PG_CONTAINER" psql -U authentik -d authentik -tAc \
    "SELECT status FROM authentik_blueprints_blueprintinstance WHERE path='workbench.yaml';" 2>/dev/null || echo "error")

admin_blueprint_status=$(docker exec "$PG_CONTAINER" psql -U authentik -d authentik -tAc \
    "SELECT status FROM authentik_blueprints_blueprintinstance WHERE path='bootstrap-admin.yaml';" 2>/dev/null || echo "error")

if [ "$workbench_blueprint_status" = "successful" ] && [ "$admin_blueprint_status" = "successful" ]; then
    echo "✅ Workbench blueprint: successful"
    echo "✅ Admin blueprint: successful"
elif [ "$workbench_blueprint_status" = "error" ] || [ "$admin_blueprint_status" = "error" ]; then
    echo "❌ ERROR: Blueprint application failed!"
    echo ""
    echo "Blueprint status:"
    echo "  Workbench blueprint: $workbench_blueprint_status"
    echo "  Admin blueprint: $admin_blueprint_status"
    echo ""
    echo "Blueprint error details:"
    echo "--- Blueprint error logs from worker ---"
    docker logs "$WORKER_CONTAINER" | grep -i "blueprint" | grep -i "error" | tail -20

    echo ""
    echo "--- Full blueprint instances ---"
    docker exec "$PG_CONTAINER" psql -U authentik -d authentik -c \
        "SELECT id, name, path, status, last_applied, last_applied_hash FROM authentik_blueprints_blueprintinstance;"

    echo ""
    echo "--- Blueprint status history ---"
    docker exec "$PG_CONTAINER" psql -U authentik -d authentik -c \
        "SELECT created, status, message FROM authentik_blueprints_blueprintstate ORDER BY created DESC LIMIT 10;"
    exit 1
elif [ -z "$workbench_blueprint_status" ] || [ -z "$admin_blueprint_status" ]; then
    echo "❌ ERROR: One or more blueprints not found!"
    echo ""
    echo "Available blueprints:"
    docker exec "$PG_CONTAINER" psql -U authentik -d authentik -c \
        "SELECT name, path, status FROM authentik_blueprints_blueprintinstance;"
    exit 1
else
    echo "⚠️  WARNING: Blueprint status not successful"
    echo "  Workbench blueprint: $workbench_blueprint_status"
    echo "  Admin blueprint: $admin_blueprint_status"
fi

echo ""

# Verify applications
echo "🔍 Verifying applications..."
app_count=$(docker exec "$PG_CONTAINER" psql -U authentik -d authentik -tAc \
    "SELECT COUNT(*) FROM authentik_core_application WHERE slug IN ('workbench-oidc', 'workbench-saml');" 2>/dev/null || echo "0")

if [ "$app_count" = "2" ]; then
    echo "✅ Applications: 2/2 created"
    docker exec "$PG_CONTAINER" psql -U authentik -d authentik -tAc \
        "SELECT '  - ' || name || ' (' || slug || ')' FROM authentik_core_application WHERE slug IN ('workbench-oidc', 'workbench-saml') ORDER BY name;"
else
    echo "❌ ERROR: Expected 2 applications, found $app_count"
    exit 1
fi

echo ""

# Verify providers
echo "🔍 Verifying providers..."

oidc_count=$(docker exec "$PG_CONTAINER" psql -U authentik -d authentik -tAc \
    "SELECT COUNT(*) FROM authentik_providers_oauth2_oauth2provider o JOIN authentik_core_provider p ON o.provider_ptr_id = p.id WHERE p.name = 'Workbench OIDC';" 2>/dev/null || echo "0")

saml_count=$(docker exec "$PG_CONTAINER" psql -U authentik -d authentik -tAc \
    "SELECT COUNT(*) FROM authentik_providers_saml_samlprovider s JOIN authentik_core_provider p ON s.provider_ptr_id = p.id WHERE p.name = 'Workbench SAML';" 2>/dev/null || echo "0")

scim_count=$(docker exec "$PG_CONTAINER" psql -U authentik -d authentik -tAc \
    "SELECT COUNT(*) FROM authentik_providers_scim_scimprovider s JOIN authentik_core_provider p ON s.provider_ptr_id = p.id WHERE p.name = 'Workbench SCIM';" 2>/dev/null || echo "0")

if [ "$oidc_count" = "1" ] && [ "$saml_count" = "1" ] && [ "$scim_count" = "1" ]; then
    echo "✅ Providers: 3/3 created"
    echo "  - OIDC (RS256 signing)"
    echo "  - SAML"
    echo "  - SCIM"
else
    echo "❌ ERROR: Provider verification failed"
    echo "  OIDC: $oidc_count/1"
    echo "  SAML: $saml_count/1"
    echo "  SCIM: $scim_count/1"
    exit 1
fi

echo ""

# Verify users
echo "🔍 Verifying users..."
user_count=$(docker exec "$PG_CONTAINER" psql -U authentik -d authentik -tAc \
    "SELECT COUNT(*) FROM authentik_core_user WHERE username IN ('akadmin', 'alice', 'bob', 'david', 'sally');" 2>/dev/null || echo "0")

if [ "$user_count" = "5" ]; then
    echo "✅ Users: 5/5 created"
    docker exec "$PG_CONTAINER" psql -U authentik -d authentik -tAc \
        "SELECT '  - ' || username || ' (' || email || ')' FROM authentik_core_user WHERE username IN ('akadmin', 'alice', 'bob', 'david', 'sally') ORDER BY username;"
else
    echo "❌ ERROR: Expected 5 users, found $user_count"
    exit 1
fi

echo ""

# Verify groups
echo "🔍 Verifying groups..."
group_count=$(docker exec "$PG_CONTAINER" psql -U authentik -d authentik -tAc \
    "SELECT COUNT(*) FROM authentik_core_group WHERE name IN ('developers', 'admins');" 2>/dev/null || echo "0")

if [ "$group_count" = "2" ]; then
    echo "✅ Groups: 2/2 created"
    echo "  - developers"
    echo "  - admins"
else
    echo "❌ ERROR: Expected 2 groups, found $group_count"
    exit 1
fi

echo ""
echo "========================================"
echo "✅ Bootstrap Validation: PASSED"
echo "========================================"
echo ""
echo "Login credentials:"
echo "  URL: http://localhost:9000"
echo "  Username: akadmin"
echo "  Password: akadmin"
echo ""
