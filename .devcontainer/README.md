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

### Optional Containers

#### Auth Proxy Containers

The dev container can be configured to use proxied authentication. This is done by running a Caddy container that acts as a reverse proxy to the Workbench container. This allows the Workbench container to be accessed on port 8787, but the Caddy container will handle the authentication. This is useful for testing Workbench's proxied authentication feature.

## Usage

### Initialize the Dev Containers

To initialize the dev containers for the first time, run the following command:

```bash
python3 ./init-containers.py
```

This will generate a `dev-*` folder for each of the platforms we build for. Each folder will contain a `devcontainer.json` file and a `docker-compose-vscode.yml` file that are used by VSCode to build and run the dev container.

### Build Dev Containers

#### Pull Images from AWS ECR

Before building the dev containers, you will need to pull the images from our AWS ECR registry. First login to the registry with the AWS cli. The preferred method to this is to [use SSO](https://positpbc.atlassian.net/wiki/spaces/ENG/pages/36343631/AWS+Single+Sign+On). 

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

#### Build Dev Containers

To open your current workspace in a dev container, open the command palette (`Ctrl+Shift+P`) and select `Remote-Containers: Open Folder in Container`. Then select which container you'd like to open. This will build the container and open the workspace in the container.

You can also use `Remote-Containers: Rebuild and Reopen in Container` to rebuild the container and reopen the workspace.

## Running Workbench

The dev containers are also configured to run Workbench when in the pro repository.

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

The dev container setup scripts (run when the dev container is built or opened) will look for a `config.toml` file at `.devcontainer/config.toml`. This file can be used to customize the dev container setup. The following options are currently supported:

```toml
[auth.proxy]
github-client-id = "client-id"
github-client-secret = "client-secret"

[user-provisioning]
token = "token"

[db]
driver = "postgres"
user = "username"
password = "password"

[lmod]
modules = ['testmodule1', "testmodule2"]
```

## Proxied Authentication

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
```

When the dev container is built, the Caddy and GitHub auth service containers will be started alongside the Workbench container. Workbench's `rserver.conf` will be configured to use proxied authentication.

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

In addition to the config you also need a package manager license this must be stored at,

`./devcontainer/containers/package-manager/ppm.lic`

This is currently very vanilla and requires additional setup to add repos and content to the package manager instance. After starting in your docker environment you can exec into the container and create a basic repo,

```
rspm create repo --name=cran --description='Cran Mirror'
rspm subscribe --repo=cran --source=cran
rspm sync --type=cran
```

Additionally it's included in docker networking so in workbench you should be able to reference it as something like,

`http://rstudio-package-manager-jammy-arm64:4242`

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

## Customizing Dev Containers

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
