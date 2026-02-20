# VSCode Dev Containers

This folder contains a collection of [VSCode Dev Containers](https://code.visualstudio.com/docs/remote/containers) to be used for development.

## Requirements

- [Docker](https://www.docker.com/)
- [VSCode](https://code.visualstudio.com/)
- [VSCode Development Extension Pack](https://marketplace.visualstudio.com/items?itemName=ms-vscode-remote.vscode-remote-extensionpack)
- [Access to our AWS ECR Registry](https://positpbc.atlassian.net/wiki/spaces/IDEWB/pages/287539395/AWS+Resources)
- [jq](https://stedolan.github.io/jq/)

## Architecture

The following diagram shows the architecture of the dev containers.

```mermaid
%%{init: {"flowchart": {"htmlLabels": false}} }%%
flowchart LR
subgraph "Workbench Dev Container"
    w(/workspace)
    b(/build)
    c(/build_cache)
    aws_c("/home/${USER}/.aws")
    ssh_c("/home/${USER}/.ssh")
    wb_port("localhost:8787 or localhost:60000 if using Auth Proxy")
end
subgraph "Docker Volumes"
    v("dev-pro-${OS-ARCH}_build_dir") -- "volume mount" --> b
    v_c("dev-pro-${OS-ARCH}_build_cache") -- "volume mount" --> c
end
subgraph "Local Machine"
  a(local rstudio-pro repository) -- "bind mount" --> w
  aws("~/.aws") -- "bind mount" --> aws_c
  ssh("~/.ssh") -- "bind mount" --> ssh_c
end
subgraph "Caddy Auth Proxy Container Optional"
    caddy_p("localhost:8787")
end
subgraph "GitHub Auth Service Container (Optional)"
    main.py
end
```

The dev containers are built using a bind mount to the local rstudio-pro repository. This allows the dev container to access the local repository and build Workbench from source. The dev container also has access to the local `.aws` and `.ssh` folders to allow access to AWS resources and SSH credentials. The build directory is mounted as a named volume to allow the build to persist between dev container sessions and improve performance (bind mounts are notoriously slower than named volumes on MacOS and Windows).

## Usage

### Initialize the Dev Containers

To initialize the dev containers for the first time, run the following command:

```bash
python3 ./init-containers.py
```

This will generate a `dev-*` folder for each of the platforms we build for. Each folder will contain a `devcontainer.json` file and a `docker-compose-vscode.yml` file that are used by VSCode to build and run the dev container.

### Build Dev Containers

#### Pull Images from AWS ECR

By default, the dev containers use images from our AWS ECR registry. Alternatively, base images from [ghcr](#alternative-using-github-container-registry-ghcr) can be used. Before building the dev containers, you will need to pull the images from our AWS ECR registry. First login to the registry with the AWS cli. The preferred method to this is to [use SSO](https://positpbc.atlassian.net/wiki/spaces/ENG/pages/36343631/AWS+Single+Sign+On).

Assuming you have set up a profile similar to this (may change depending on your given role):
```
[profile RStudioMain-IDETeam]
sso_start_url = https://rstudio.awsapps.com/start
sso_region = us-east-2
sso_account_id = 263245908434
sso_role_name = IDETeam
```

You can login to the registry with the following command:

```bash
aws sso login --profile RStudioMain-IDETeam
```

Then login to the registry with the following command:

```bash
docker login -u AWS -p $(aws ecr get-login-password --region us-east-1 --profile RStudioMain-IDETeam) 263245908434.dkr.ecr.us-east-1.amazonaws.com
```

Docker will now be able to pull images from the registry when building the dev containers.

*Note: Attempting to run a dev container without running `docker login` will result in an error.*

#### Alternative: Using GitHub Container Registry (GHCR)

As an alternative to AWS ECR, you can use images from GitHub Container Registry (GHCR). To enable this, add the following to your `config.toml` file:

```toml
[devcontainer]
use-ghcr = true
```

Since the GHCR registry is private, you'll need to authenticate with GitHub:

```bash
# Generate a GitHub Personal Access Token with read:packages scope at:
# https://github.com/settings/tokens/new?scopes=read:packages
# Make sure to also Authorize the token for the rstudio org.

# Login to GHCR with your token
echo $GITHUB_TOKEN | docker login ghcr.io -u USERNAME --password-stdin
```

Replace `USERNAME` with your GitHub username and `$GITHUB_TOKEN` with your personal access token.

**Note for Mac users with Apple Silicon:** x86_64 images may not work correctly due to the way the image metadata is published on GHCR.

#### Build Dev Containers

To open your current workspace in a dev container, open the command palette (`Ctrl+Shift+P`) and select `Remote-Containers: Open Folder in Container`. Then select which container you'd like to open. This will build the container and open the workspace in the container.

You can also use `Remote-Containers: Rebuild and Reopen in Container` to rebuild the container and reopen the workspace.

## Running Workbench

The dev containers are also configured to run Workbench when in the pro repository.

### Authentication

By default, the dev containers use PAM authentication for Workbench. The dev container creates a user with the same UID, GID, and username as your local user. The password for this user is set to match the username. For example, if your local username is `alice`, the
login credentials for Workbench will be `alice:alice`.

### License file

To run Workbench, a valid license file ending in `.lic` should be present in the `.devcontainer/containers/workbench-dev` folder. This file will be copied into the dev container when it is built.

### Managing rserver and rstudio-launcher

Typically `rstudio-server start`, `rstudio-launcher start`, and other similar commands would be used to manage the Workbench and launcher services. The dev containers, however, are set up to use `supervisord` since `systemd` is not available in docker containers. This means that the services are managed by `supervisord` and can be controlled using the `supervisorctl` command.

For instance:

```bash
# See the status of the services
supervisorctl status
# Start Workbench
supervisorctl start rstudio-workbench
# Restart both services
supervisorctl restart all
# Stop launcher
supervisorctl stop rstudio-launcher
```

## Config file

The dev container setup scripts (run when the dev container is built or opened) will look for a `config.toml` file at `.devcontainer/config.toml`. This file can be used to customize the dev container setup.

### Available `config.toml` Options

The following table describes the available options for the `config.toml` file:

| Section                                 | Key                         | Type     | Default          | Description                                 |
| --------------------------------------- | --------------------------- | -------- | ---------------- | ------------------------------------------- |
| `devcontainer`                          | `container-prefix`          | string   | -                | Prefix for container names                  |
| `devcontainer`                          | `local-pwb-port`            | string   | `"8787"`         | Port to expose Workbench on the host        |
| `devcontainer`                          | `local-metrics-port`        | string   | `"8989"`         | Port to expose metrics on the host          |
| `devcontainer`                          | `hot-reload-port`           | string   | `"4001"`         | Port for hot reload                         |
| `devcontainer`                          | `add-launch-configurations` | bool     | `true`           | Whether to add VSCode launch configurations |
| `devcontainer`                          | `use-ghcr`                  | bool     | `false`          | Use GHCR instead of AWS ECR for base images |
| [`auth.proxy`](#proxied-authentication) | `github-client-id`          | string   | -                | GitHub OAuth app client ID                  |
| [`auth.proxy`](#proxied-authentication) | `github-client-secret`      | string   | -                | GitHub OAuth app client secret              |
| [`auth.proxy`](#proxied-authentication) | `rstudio-passthrough-groups`| string   | -                | Groups that will be added to each user.     |
| [`auth`](#auth-service-integration)     | `mode`                      | string   | `"local"`        | Authentication mode (`local`, `saml`, `oidc`) |
| `user-provisioning`                     | `token`                     | string   | -                | User provisioning token                     |
| `db`                                    | `driver`                    | string   | -                | Database driver (`postgres`)                |
| `db`                                    | `user`                      | string   | `"rstudio"`      | Database username                           |
| `db`                                    | `password`                  | string   | `"rstudio"`      | Database password                           |
| `db`                                    | `database`                  | string   | `"rstudio"`      | Database name                               |
| [`kubernetes`](#kubernetes)             | `enabled`                   | bool     | -                | Whether to enable Kubernetes                |
| [`lmod`](#lmod-modules)                 | `modules`                   | string[] | `["testmodule"]` | List of lmod modules to create              |
| [`package-manager`](#package-manager)   | `enabled`                   | bool     | -                | Whether to enable Package Manager           |
| `external-proxy`                        | `enabled`                   | bool     | -                | Whether to enable external proxy            |
| [`workspaces`](#multi-root-workspaces)  | -                           | array    | -                | List of workspace objects                   |
| [`workspaces`](#multi-root-workspaces)  | `name`                      | string   | -                | Name of the workspace                       |
| [`workspaces`](#multi-root-workspaces)  | `host_path`                 | string   | -                | Path to the workspace on the host           |
| [`named-volumes`](#named-volumes)       | -                           | array    | -                | List of named volume objects                |
| [`named-volumes`](#named-volumes)       | `name`                      | string   | -                | Name of the volume                          |
| [`named-volumes`](#named-volumes)       | `path`                      | string   | -                | Path to mount the volume in container       |
| [`named-volumes`](#named-volumes)       | `include_os_arch_in_name`   | bool     | `false`          | Whether to include OS-ARCH in volume name   |
| [`load-balancing`](#load-balancing)     | `enabled`                   | bool     | -                | Whether to enable a 2-node LB cluster       |

### Using dev containers outside of VS Code

Run the script `.devcontainer/utils/install-devc.sh` to install some helper tools.

By default, these tools are installed to `~/.local/bin` or `~/bin`. To install to a different location, pass a path to `install-devc.sh`.

Two commands are installed: `devc` and `devcsh`. `devc` automatically handles logging into AWS and Docker and provides options to start, stop, and rebuild dev containers. `devcsh` runs a command (by default, a shell) in a running dev container.

For more information, consult `devc --help`.


## Auth Service Integration

The dev container can be configured to use different authentication modes for Workbench. There are two main approaches to authentication in the dev container:

### Proxied Authentication

The dev container can be configured to use proxied authentication. This is done by running a Caddy container that acts as a reverse proxy to the Workbench container. This allows the Workbench container to be accessed on port 8787, but the Caddy container will handle the authentication. This is useful for testing Workbench's proxied authentication feature.

To enable proxied authentication, set the `auth.proxy` section in the `config.toml` file. The `github-client-id` and `github-client-secret` should be set to the client ID and secret of a GitHub OAuth app. Follow the instructions on [Creating an OAuth app](https://docs.github.com/en/apps/oauth-apps/building-oauth-apps/creating-an-oauth-app) for GitHub to create an OAuth app.

When configuring the OAuth app, the following settings should be used:
- Homepage URL: http://localhost:8787
- Authorization callback URL: http://localhost:8787/callback

Copy the client ID and secret into the `config.toml` file:

```toml
[auth.proxy]
github-client-id = "client-id"
github-client-secret = "client-secret"

# optionally roles can be passed through and each user will be assigned these roles on login.
rstudio-passthrough-groups = "important,very-important"
```

When the dev container is built, the Caddy and GitHub auth service containers will be started alongside the Workbench container. Workbench's `rserver.conf` will be configured to use proxied authentication.

### Authentik Authentication Service

The dev container can also be configured to use the Authentik authentication service for more advanced authentication scenarios. This includes support for ODIC, SAML, and SCIM user provisioning. The auth service is a complete identity provider that runs alongside the Workbench container.

#### Important Limitations

1. **x86 Architecture Only**: The auth service is currently only available for x86_64 architecture and is not supported on ARM-based systems (like Apple M1/M2/M3). This is because the saml and openid binaries are not built for ARM.

2. **Host File Configuration Required**: For proper functionality, you need to add the following entry to your host machine's `/etc/hosts` file:
   ```
   127.0.0.1 auth-server
   ```

To enable the auth service, set the `auth.mode` parameter in your `config.toml` file:

```toml
[auth]
mode = "oidc"  # Options: "local" (default), "saml", "oidc"
```

When the dev container is built, an Authentik server will be started alongside the Workbench container with pre-configured users, applications, and providers.

#### Default Credentials

The Authentik admin interface is accessible at http://localhost:9000 with these credentials:
- Username: akadmin
- Password: localdev

Pre-configured test users for Workbench:
- Standard Users:
  - Username: wb-1, wb-2, wb-3
  - Password: localdev
- Admin User:
  - Username: wb-admin
  - Password: localdev

## lmod modules

`lmod` is a tool which use used to manage environments modules. We integrate with it directly to support [adjusting to different environemnts and R versions](https://docs.posit.co/ide/server-pro/r/using_multiple_versions_of_r.html#extended-r-version-definitions) in the ide.

A minimal config will just produce a single module called `testmodule`.

``` toml
[lmod]
```

Additionally this supports multiple modules though the contents are very similar.

``` toml
[lmod]
modules = ['testmodule1', "testmodule2"]
```

A test script which is helpful for viewing relevant variables in the IDE + workbench jobs is as follows.

``` R
# a flag that should be set if the test module is run
print(Sys.getenv("TESTMODULE_ENABLED"))

# the init script being run if modules-bin-path is set it should display your init file. If it's blank it's running ~/.bashrc the default.
print(Sys.getenv("RSTUDIO_R_MODULE_SCRIPT"))

# the module that's loaded - note that the R version with the module must be selected when dispatching the job for this to show up.
print(Sys.getenv("RSTUDIO_R_MODULE"))
```

If you need to debug module loading the following commands can be helpful,

``` bash
# these commands load an initialize script provided by lmod as --rcfile this script is sourced prior to running any module
# commands in workbench

# show availible modules
/bin/bash --rcfile /usr/share/lmod/lmod/init/bash -l -c "module avail"

# check the environment variable associated
/bin/bash --rcfile /usr/share/lmod/lmod/init/bash -l -c "module load testmodule; env | grep TESTMODULE_ENABLED"

# configure lmod to run for your current user
source /usr/share/lmod/lmod/init/bash
module avail
```

## Package Manager

This adds a package manager instance to the dev container environment,

``` toml
[package-manager]
enabled = true
```

This will result in a Package Manager instance being added to your local docker environment - and the instance will be integrated with Workbench.

In addition to the config you also need a package manager license this must be stored at,

`./devcontainer/containers/package-manager/ppm.lic`

This is currently very vanilla and requires additional setup to add repos and content to the package manager instance. After starting in your docker environment you can exec into the container and create a basic repo,

```
rspm create repo --name=cran --description='Cran Mirror'
rspm subscribe --repo=cran --source=cran
rspm sync --type=cran
```

## Claude Code

The dev containers include [Claude Code](https://docs.claude.com/claude-code), Anthropic's official AI-powered coding assistant, which provides both a command-line interface and VSCode extension integration.

### Setup

Claude Code CLI is automatically installed in the dev container via npm. The `RSTUDIO_NODE_PATH` environment variable is automatically configured from your host environment to locate Node.js.

Your Claude configuration directory (`~/.claude`) is automatically mounted into the dev container, so your settings and profiles will persist across container rebuilds.

The Claude Code CLI automatically connects to the Claude VSCode extension when available, providing seamless integration between terminal and editor-based AI assistance.

### Authentication with AWS Bedrock

To configure Claude Code to use AWS Bedrock, follow the setup instructions on the [Claude Code Bedrock Confluence page](https://positpbc.atlassian.net/wiki/spaces/CLOUDOPS/pages/1677197344/Claude+Code+Bedrock).

### Usage

Once configured, you can use Claude Code directly in the dev container terminal:

```bash
# Start an interactive chat session
claude

# Resume a previous session
claude --resume

# Ask Claude a one-off question
claude "How do I fix this TypeScript error?"

# Get help with available commands
claude --help
```

See the [Claude Code documentation](https://docs.claude.com/claude-code) for more information on available commands and features.

## Load Balancing

The dev container can be configured to run a 2-node load-balanced Workbench cluster for testing multi-node features locally.

### Setup

Enable load balancing in your `config.toml` file:

```toml
[load-balancing]
enabled = true
```

This will:
- Add a secondary Workbench node (`workbench-node2`) to the environment
- Auto-enable PostgreSQL (required for load balancing)
- Configure both nodes with matching `secure-cookie-key`, `load-balancer`, and `launcher.conf` settings
- Install a `node2` convenience script on the primary node

The primary node is accessible at `localhost:8787` and the secondary at `localhost:8788`.

> **Note:** The database is wiped on each container start to avoid stale cluster key mismatches across rebuilds.

### The `node2` Command

A `node2` convenience script is available on the primary node for interacting with the secondary:

```bash
# Open an interactive shell on node2
node2

# Sync cmake-installed binaries and config to node2, then restart its services
node2 sync

# Restart/stop/start services on node2
node2 restart
node2 stop
node2 start

# Check service status on node2
node2 status

# Run an arbitrary command on node2
node2 rstudio-server list-nodes
```

### Development Workflow

After building and installing with cmake:

```bash
# Restart primary
supervisorctl restart all

# Sync binaries + config to secondary and restart it
node2 sync
```

### Verification

1. `rstudio-server list-nodes` should show 2 online nodes
2. Access `localhost:8787` (node1) and `localhost:8788` (node2)
3. Login on both, start sessions, and verify they appear in `rstudio-server node-status`

## Kubernetes

The dev containers can also be configured to run a Kubernetes cluster alongside the Workbench dev container for running sessions in the cluster. This is done by running using k3d to create a k3s cluster in the same docker network as the Workbench container.

### Prerequisites

- Install [k3d](https://k3d.io/)
- Use python >3.11
- Install python requirements with `pip install -r .devcontainer/utils/requirements.txt`

The cluster can be enabled by adding the following to the `config.toml` file:

```toml
[kubernetes]
enabled = true
```

 The `.devcontainer/utils/setup_k8s.py` script will be run when building and running the devcontainer to set up the k3d cluster and configure it for use with the job launcher. The script will also build a session image from `.devcontainer/containers/session-image` and push it to the local k3d registry. The setup scripts will also create all of the necessary launcher configuration files for use with the cluster.

### Workbench Session Init and Workbench Session images

The dev containers currently do not set up session init and session images in the configuration. This setup must be performed manually.

If you are using dev containers on an x86_64 system, it can be sufficient to use our official images from docker hub:

- [Workbench session init](https://hub.docker.com/r/rstudio/workbench-session-init/tags)
- [Workbench session](https://hub.docker.com/r/rstudio/workbench-session/tags)

For example, update `rserver.conf`:

```ini
launcher-sessions-auto-update=1
launcher-sessions-container-image=rstudio/workbench-session:ubuntu2204-r4.4.0_4.3.3-py3.12.1_3.11.7
launcher-sessions-init-container-image-name=rstudio/workbench-session-init
launcher-sessions-init-container-image-tag=ubuntu2204
```

And in `launcher.kubernetes.profiles.conf`:

```ini
[*]
container-images = rstudio/workbench-session:ubuntu2204-r4.4.0_4.3.3-py3.12.1_3.11.7
```

### Building the Workbench Session Init and Workbench Session images

If you are on an arm64 dev container, or simply wish to build and use custom session init images, follow these instructions.

k3d supplies a local registry that can be used to build and push images and be available to the k3d cluster:

```bash
$ docker ps | grep registry
a286597bdf32  registry:2  "/entrypoint.sh /etc…"  0.0.0.0:57868->5000/tcp  workbench-cluster-jammy-arm64-registry
```

Note the local port (it may be different on your system): `57868`.

When building and pushing these images, the dev container must already be running.

#### Building the session image

On your local machine (not inside the dev container):

```bash
docker build -t localhost:57868/workbench-session:noble -f .devcontainer/containers/session/Dockerfile.noble .devcontainer/containers
docker push localhost:57868/workbench-session:noble
```

Optionally, build and push the rhel9 container:

```bash
docker build -t localhost:57868/workbench-session:rhel9 -f .devcontainer/containers/session/Dockerfile.rhel9 .devcontainer/containers
docker push localhost:57868/workbench-session:rhel9
```


#### Building the session init image

```bash
docker build -t localhost:57868/workbench-session-init:latest .devcontainer/containers/session-init
docker push localhost:57868/workbench-session-init:latest
```

By default, this will build using the latest session components. You can also pass a branch name to the build to use a specific version of the session components. For example:

```bash
docker build -t localhost:57868/workbench-session-init:latest --build-arg BRANCH_NAME=mariposa-orchid .devcontainer/containers/session-init
```

The session components in the build can also be modified by creating a `rstudio-server` folder:

```bash
mkdir -p .devcontainer/containers/session-init/rstudio-server
```

The contents of this folder will be copied into `/usr/lib/rstudio-server` in the session init image, allowing you to override any of the session components.

#### Update the configuration

Update `rserver.conf`:

```ini
launcher-sessions-auto-update=1
launcher-sessions-container-image=workbench-cluster-jammy-arm64-registry:5000/workbench-session:noble
launcher-sessions-init-container-image-name=workbench-cluster-jammy-arm64-registry:5000/workbench-session-init
launcher-sessions-init-container-image-tag=latest
```

Note that we use the registry's internal DNS name and internal port (5000) to access the registry from within the k3d cluster.

Update `launcher.kubernetes.profiles.conf`:

```ini
[*]
container-images = workbench-cluster-jammy-arm64-registry:5000/workbench-session:noble
```

## Customizing Dev Containers

### Multi-root Workspaces

The dev containers can be configured to use multi-root workspaces. This is done by adding `[[workspaces]]` entries to your `config.toml` file. For example, if my local machine has the following folder structure:

```
.
├── rstudio-pro
│   ├── .devcontainer
├── foo
│   └── src
└── bar
    └── src
```

And I want to add `foo` and `bar` as workspaces in the dev container, I can add the following to my `config.toml` file:

```toml
[[workspaces]]
name = "Foo"
path = "../foo"

[[workspaces]]
name = "Bar"
path = "../bar"
```

This will result in a multi-root workspace with three folders: `Workbench` (`rstudio-pro`), which is always added by default, `Foo`, and `Bar`. The `name` field is used to set the name of the folder in the workspace. The `path` field is used to set the local machine path to the folder relative to the `rstudio-pro` folder.

> [!IMPORTANT]
> By default, the dev container will not open the workspace as multi-root. Once the dev container is running, you will need to open the command palette (`Ctrl+Shift+P`) and select `File: Open Workspace from File` and select `/workspace/.code-workspace` to open the workspace as multi-root. It may be possible to use the [Auto-Open Workspace](https://marketplace.visualstudio.com/items?itemName=zoma.vscode-auto-open-workspace) extension to automatically open the workspace.

### Named Volumes

The dev containers support adding additional named volumes. This is done by adding `[[named-volumes]]` entries to your `config.toml` file. For example, if I want to add a named volume called `my-volume`, I can add the following to my `config.toml` file:

```toml
[[named-volumes]]
name = "my_volume"
path = "/my-volume"
include_os_arch_in_name = true
```

This will create a named volume called `my_volume-${OS-ARCH}` and mount it to `/my-volume` in the dev container. The `include_os_arch_in_name` field is used to include the OS and architecture in the name of the volume. This is useful for ensuring that the volume is unique to the OS and architecture of the dev container.

### Custom scripts

When the `init-containers.py` script is run, it will create a `init-dev.sh` script (which is git ignored) that is run when the dev container is built. This script can be used to customize the dev container. For example, you can install additional packages or run additional scripts to set up your environment.

### Customizing the dev container

When `init-containers.py` is run, it will also look for a `devcontainer_dev.json` file in the `.devcontainer` folder. This file can be used to customize the dev container. For example, you can add additional extensions to be installed in the dev container.

For example:

```json
{
    "extensions": [
        "ms-python.python",
        "ms-toolsai.jupyter"
    ]
}
```

This json file will be merged with the base dev container template and override any values that are present in the base template.

### Customizing Workbench

When the dev container runs, it will look in `conf` for configuration files. This folder is git ignored and can be used to customize the Workbench configuration. For example, you can add a `conf/etc/rstudio/rserver.conf` file to customize the file within the dev container. The container will attempt to merge the contents of each file if it is already present in the container. The following formats are currently supported for merging:

- INI/conf
