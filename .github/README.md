Workbench
=============================================================================

Workbench is a server application that provides an integrated way to run different sessions, including RStudio IDE, Jupyter Notebooks, VS Code, and Positron Sessions.

This repository contains a number of main components:

## Source Code Structure

### Workbench Components
- **Server** (`src/cpp/server/`): Main RStudio server implementation
- **Session** (`src/cpp/session/`): R session management
- **Monitor** (`src/cpp/monitor/`): System monitoring services
- **Admin UI** (`src/go/admin_ui/`): Administrative web interface
- **DB Migrate** (`src/go/db_migrate/`): Database schema management
- **User Service** (`src/go/user_service/`): User authentication and management
- **Supervisor** (`src/go/supervisor/`): Process management
- **User Service NSS** (`src/rust/user_service_nss/`): Name service switch integration

### Web Applications
- **Homepage** (`src/cpp/session/workspaces/homepage`): Workbench homepage
- **Homepage (legacy)** (`src/cpp/session/workspaces/www-sources`): Legacy Workbench homepage
- **Admin** (`src/cpp/server/admin/www-sources`): Admin web app
- **Config UI** (`src/go/admin_ui/web`): Configuration Manger (part of Admin web app)

### Shared Libraires
- **Core** (`src/cpp/core/`): Shared core library (shared with RStudio IDE and launcher)
- **Server Core** (`src/cpp/server_core/`): Core server functionality
- **Shared Core** (`src/cpp/shared_core/`): Common libraries shared across components (shared with RStudio IDE and launcher)

### Public APIs (`src/cpp/server/workbench-api`)
- **Workbench Pulbic API** RESTful API for external integrations and extensions

## Development Environment

### Dev Container Setup

Workbench development is primarily done using VS Code Dev Containers, which provide a consistent development environment across different platforms.

Initial instructions for setting up dev containers can be found on Workbench's Confluence page: [Workbench Dev Container VScode Setup](https://positpbc.atlassian.net/wiki/spaces/IDEWB/pages/1122664496/Local+development+with+dev+containers+and+vscode).

#### Key Features

The environment can be customized via `.devcontainer/config.toml` with options for:
- Port configuration
- Authentication setup
- Database settings
- Kubernetes integration
- Workspace configuration
- Additional volume mounts

For full documentation on dev container setup and configuration, see `.devcontainer/README.md`.

## Relationship with RStudio IDE

The [RStudio IDE](https://github.com/rstudio/rstudio) is regularly merged into this repository. It's important to apply changes to open source files in both this repository and the RStudio IDE repository to ensure consistency.

## Other Documentation

- [IDE and Workbench Confluence Page](https://positpbc.atlassian.net/wiki/spaces/IDEWB/pages/1580269653/Team+Overview)
- [Notable Related Repositories](https://positpbc.atlassian.net/wiki/spaces/IDEWB/pages/286294088/Notable+GitHub+Repos)
