# Authentik for Local Development

This directory contains a Docker Compose setup for [Authentik](https://goauthentik.io/), configured for local development in devcontainers. Authentik is an open-source Identity Provider that provides authentication, authorization, and single sign-on (SSO) capabilities.

> **Note:** All configuration is done through bootstrapping and the database + redis instances are ephemeral. Any changes through the UI will be lost on restart.

## Overview

This setup includes:

- Authentik server and worker containers
- PostgreSQL database for persistent storage
- Redis for caching and task queue
- MailHog for email testing (accessible at http://localhost:8025)
- Bootstrap configurations for users, groups, and providers

## Quick Start

1. In your dev containers project.toml file select an auth mode,

```toml
[auth]
mode = "oidc"  # Options: "local" (default), "saml", "oidc"
```

2. If something seems amis validate the bootstrap (recommended):
   ```bash
   ./validate-bootstrap.sh
   ```

   This script checks that:
   - All services are healthy
   - The workbench blueprint applied successfully
   - All applications, providers, users, and groups were created
   - If validation fails, it shows clear error messages

3. Access the Authentik admin interface:
   - URL: http://localhost:9000
   - Username: akadmin
   - Password: akadmin

4. Use the pre-configured test users:
   - Development User:
     - Username: wb-1, wb-2, wb-2, wb-admin
     - Password: wb-1, wb-2, wb-2, wb-admin

## Bootstrap Configuration

The boostrap configuration is loaded on container start and the data in the database is ephemeral. 

### Users and Groups
- Admin user 
- Dev users

### Providers + Applications
- Workbench OIDC
- Workbench SAML
- Workbench SCIM

## Workbench Integration

When used with dev containers this auth service is integrating with Workbench running on http://localhost:8787.

## Customization

### Configuration

All configuration values are hardcoded in the `docker-compose.yml` file for local development:
- Database credentials
- Admin user credentials
- Email settings
- Authentik version
- Port mappings

This approach simplifies setup and ensures consistency across development environments.

### Blueprints Configuration

Authentik uses the official blueprints system for configuration. Modify the files in this directory:
- `boostrap-admin.yaml`: Define the admin user.
- `workbench.yaml`: Configure the providers, applications, users and groups.

These blueprints are automatically discovered and applied by Authentik. You can learn more about blueprints in the [official documentation](https://docs.goauthentik.io/customize/blueprints/).

### Validation

Resource creation and errors from bootstrapping can be displayed through the validate-boostrap.sh script.

## Security

This configuration is designed for local development only,
- TLS is disabled.
- All credentials are hardcoded.
