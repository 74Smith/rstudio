import os
import pwd
import sys
import tomllib
from setup_k8s import setup_k8s
from add_launch_configs import add_launch_configs
import yaml
import json

# Create .env file for docker-compose

# Read in the config.toml file if it exists
config = {}
if os.path.exists(".devcontainer/config.toml"):
    with open(".devcontainer/config.toml", "rb") as config_file:
        config = tomllib.load(config_file)

env = {}
os_arch = sys.argv[1]

# Get the branch name from the release file make lowercase and replace spaces with -
with open("version/RELEASE") as release_file:
    branch_name = release_file.read().lower().replace(" ", "-")
    env["BRANCH_NAME"] = branch_name

env['EXTERNAL_WORKBENCH_PORT'] = "8787"
env['EXTERNAL_METRICS_PORT'] = "8989"
env['EXTERNAL_HOT_RELOAD_PORT'] = "4001"

dev_container = config.get("devcontainer")
if dev_container:
    container_prefix = dev_container.get("container-prefix")
    if container_prefix:
        env["CONTAINER_PREFIX"] = f"{container_prefix}-"
    workbench_port = dev_container.get("local-pwb-port")
    if workbench_port:
        env['EXTERNAL_WORKBENCH_PORT'] = workbench_port
    metrics_port = dev_container.get("local-metrics-port")
    if metrics_port:
        env['EXTERNAL_METRICS_PORT'] = metrics_port
    hot_reload_port = dev_container.get("hot-reload-port")
    if hot_reload_port:
        env["EXTERNAL_HOT_RELOAD_PORT"] = hot_reload_port
    add_launch_configurations = dev_container.get("add-launch-configurations", True)
    if add_launch_configurations:
        add_launch_configs()
    use_ghcr = dev_container.get("use-ghcr", False)
    if use_ghcr:
        env["BASE_IMAGE_REGISTRY"] = "ghcr.io/rstudio/rstudio-pro/build"

# Set default BASE_IMAGE_REGISTRY if not already set
if "BASE_IMAGE_REGISTRY" not in env:
    env["BASE_IMAGE_REGISTRY"] = "263245908434.dkr.ecr.us-east-1.amazonaws.com/jenkins/ide"

env["AUTH_PROXY_SERVICE"] = "../docker-compose.yml"
env["GITHUB_AUTH_SERVICE"] = "../docker-compose.yml"
env["POSTGRES_SERVICE"] = "../docker-compose.yml"
env["PROMETHEUS_SERVICE"] = "../docker-compose.yml"
env["EXTERNAL_PROXY_SERVICE"] = "../docker-compose.yml"
env['PACKAGE_MANAGER_SERVICE'] = "../docker-compose.yml"
env["AUTH_SERVICE"] = "../docker-compose.yml"
env["NAMED_VOLUMES"] = "../docker-compose.yml"
env["LOAD_BALANCING_SERVICE"] = "../docker-compose.yml"
auth = config.get("auth")
if auth:
    proxy = auth.get("proxy")
    if proxy:
        env["RSTUDIO_PASSTHROUGH_GROUPS"] = proxy.get("rstudio-passthrough-groups") or ""
        env["GITHUB_AUTH_CLIENT_ID"] = proxy.get("github-client-id") or ""
        env["GITHUB_AUTH_CLIENT_SECRET"] = proxy.get("github-client-secret") or ""
        env["SESSION_SECRET"] = os.urandom(64).hex()
        env["AUTH_PROXY_SERVICE"] = "../auth-proxy/docker-compose.yml"
        env["GITHUB_AUTH_SERVICE"] = "../github-auth-server/docker-compose.yml"
        env["GH_AUTH_PROXY"] = "1"
        # Set something abritrarily high because we aren't going to use it.
        env["EXTERNAL_WORKBENCH_PORT"] = "60000"
    
    auth_mode = auth.get('mode', 'local')
    env['AUTH_MODE'] = auth_mode
    if auth_mode != 'local':
        env['AUTH_SERVICE'] = '../auth/docker-compose.yml'

    # user creation is enabled by default for SAML and OIDC, disabled by default for local
    user_creation_default = True if auth_mode in ['saml', 'oidc'] else False
    user_creation = auth.get("user-creation", user_creation_default)
    if user_creation:
        env["USER_CREATION_ENABLED"] = "1"

workspaces = config.get("workspaces")
workspace_folders = []
if workspaces:
    assert isinstance(workspaces, list), "Workspaces must be a list"
    for workspace in workspaces:
        assert isinstance(workspace, dict), "Workspaces must be a list of dictionaries"
        assert "name" in workspace, "Workspaces must have a name"
        assert "host_path" in workspace, "Workspaces must have a host_path"
        workspace_folders.append(workspace)
    volumes = []
    folders = []
    for workspace in workspace_folders:
        path = os.path.abspath(workspace["host_path"])
        path = os.path.relpath(
            path, os.path.join(os.getcwd(), ".devcontainer/containers/workbench-dev")
        )
        basename = os.path.basename(path)
        volumes.append(f"{path}:/workspace/{basename}")
        folders.append(
            {
                "name": workspace["name"],
                "path": f"/workspace/{basename}",
            }
        )
    volumes.append("../../..:/workspace/rstudio-pro")
    folders.append(
        {
            "name": "Workbench",
            "path": "/workspace/rstudio-pro",
        }
    )
    workspace_compose = {
        "name": "Workspaces",
        "services": {"workspace": {"volumes": volumes}},
    }
    with open(
        ".devcontainer/containers/workbench-dev/workspace-volumes.yml", "w"
    ) as workspace_file:
        yaml.dump(workspace_compose, workspace_file)
    code_workspace = {
        "folders": folders,
    }
    with open(
        ".devcontainer/containers/workbench-dev/.code-workspace", "w"
    ) as workspace_file:
        json.dump(code_workspace, workspace_file, indent=4)
else:
    workspace_compose = {
        "name": "Workspaces",
        "services": {"workspace": {"volumes": ["../../..:/workspace"]}},
    }
    with open(
        ".devcontainer/containers/workbench-dev/workspace-volumes.yml", "w"
    ) as workspace_file:
        yaml.dump(workspace_compose, workspace_file)


userProvisioning = config.get("user-provisioning")
if userProvisioning:
    token = userProvisioning.get("token")
    if token:
        env["USER_PROVISIONING_TOKEN"] = token

db = config.get("db")
if db:
    driver = db.get("driver")
    if driver == "postgres":
        env["POSTGRES_SERVICE"] = "../postgres/docker-compose.yml"
        env["POSTGRES_USER"] = db.get("user") or "rstudio"
        env["POSTGRES_PASSWORD"] = db.get("password") or "rstudio"
        env["POSTGRES_DB"] = db.get("database") or "rstudio"

load_balancing = config.get("load-balancing")
if load_balancing and load_balancing.get("enabled"):
    env["LOAD_BALANCING_ENABLED"] = "1"
    env["LOAD_BALANCING_SERVICE"] = "workbench-node2.yml"
    # Auto-enable PostgreSQL if not already configured (required for load balancing)
    if env["POSTGRES_SERVICE"] == "../docker-compose.yml":
        env["POSTGRES_SERVICE"] = "../postgres/docker-compose.yml"
        env["POSTGRES_USER"] = "rstudio"
        env["POSTGRES_PASSWORD"] = "rstudio" # pragma: allowlist secret
        env["POSTGRES_DB"] = "rstudio"

prometheus = config.get("prometheus")
if prometheus:
    env["PROMETHEUS_SERVICE"] = "../prometheus/docker-compose.yml"
    with open(".devcontainer/containers/prometheus/prometheus.yml.tpl", "r") as config_file_template:
        config_template = config_file_template.read()
    config_template = config_template.replace("<target_machine>", f"{env.get('CONTAINER_PREFIX', '')}workbench-{os_arch}")
    with open(".devcontainer/containers/prometheus/prometheus.yml", "w") as config_file:
        config_file.write(config_template)

k8s = config.get("kubernetes")
if k8s and k8s.get("enabled"):
    setup_k8s(env, os_arch, branch_name)

lmod = config.get("lmod")
if lmod:
    env["LMOD_MODULES"] = ",".join(lmod.get("modules")) or "testmodule"




# exit 1 if not 2 arguments
if len(sys.argv) != 2:
    print("Usage: {} <OS-ARCH>".format(sys.argv[0]))
    sys.exit(1)

# Check if current directory is either rstudio or rstudio-pro and exit otherwise using basename
if os.path.basename(os.getcwd()) not in ["rstudio", "rstudio-pro"]:
    print(
        "Error: This script must be run from either the rstudio or rstudio-pro directory"
    )
    sys.exit(1)

# Set OS-ARCH
env["OS_ARCH"] = os_arch
env["ARCH"] = env["OS_ARCH"].split("-")[1]

package_manager = config.get("package-manager")
if package_manager and package_manager.get('enabled'):
    env['PACKAGE_MANAGER_SERVICE'] = "../package-manager/docker-compose.yml"
    env['PACKAGE_MANAGER_URL'] = f"http://rstudio-package-manager-{env['OS_ARCH']}:4242"

external_proxy = config.get("external-proxy")
if external_proxy:
    enabled = external_proxy.get("enabled")
    if enabled:
        env["EXTERNAL_PROXY_SERVICE"] = "../external-proxy/docker-compose.yml"
        env["HTTP_PROXY"] = (
            f"http://{env['CONTAINER_PREFIX']}external_proxy-{env['OS_ARCH']}:3128"
        )
        env["HTTPS_PROXY"] = (
            f"http://{env['CONTAINER_PREFIX']}external_proxy-{env['OS_ARCH']}:3128"
        )
        env["NO_PROXY"] = "localhost,172.0.0.0/8"

named_volumes = config.get("named-volumes")
if named_volumes:
    assert isinstance(named_volumes, list), "Named volumes must be a list"
    volume_mounts = []
    volumes = {}
    for volume in named_volumes:
        assert isinstance(volume, dict), "Named volumes must be a list of dictionaries"
        assert "name" in volume, "Named volumes must have a name"
        assert "path" in volume, "Named volumes must have a path"
        name = volume["name"]
        assert isinstance(
            name, str
        ), "Attribute 'name' in named volume must be a string"
        path = volume["path"]
        assert isinstance(
            path, str
        ), "Attribute 'path' in named volume must be a string"
        include_os_arch_in_name = volume.get("include_os_arch_in_name", False)
        if include_os_arch_in_name:
            name = f"{name}-{env['OS_ARCH']}"
        assert isinstance(
            include_os_arch_in_name, bool
        ), "Attribute 'include_os_arch_in_name' in named volume must be a boolean"
        volume_mounts.append(f"{name}:{path}")
        volumes[name] = {
            "name": name,
        }

    with open(
        ".devcontainer/containers/workbench-dev/workspace-volumes.yml", "r"
    ) as workspace_file:
        workspace_compose = yaml.safe_load(workspace_file)
        workspace_compose["services"]["workspace"]["volumes"].extend(volume_mounts)
        with open(
            ".devcontainer/containers/workbench-dev/workspace-volumes.yml", "w"
        ) as workspace_file:
            yaml.safe_dump(workspace_compose, workspace_file)

    env["NAMED_VOLUMES"] = "named-volumes.yml"
    with open(
        ".devcontainer/containers/workbench-dev/named-volumes.yml", "w"
    ) as named_volumes_file:
        yaml.dump(
            {
                "volumes": volumes,
            },
            named_volumes_file,
        )

# Get the branch name from the release file make lowercase and replace spaces with -
with open("version/RELEASE") as release_file:
    env["BRANCH_NAME"] = release_file.read().lower().replace(" ", "-")

# Get username and set USERNAME variable
try:
    env["USERNAME"] = os.getlogin()
except OSError:
    name = os.environ.get("USER") or os.environ.get("LOGNAME")
    if not name:
        try:
            name = pwd.getpwuid(os.getuid()).pw_name
        except KeyError:
            sys.exit(f"Error: Cannot determine username for UID {os.getuid()}")
    env["USERNAME"] = name
# Get USER_ID
env["UID"] = os.getuid()

# Set AWS_ARCH based on ARCH. x86_64 stays the same, arm64 becomes aarch64
if env["ARCH"] == "x86_64":
    env["AWS_ARCH"] = "x86_64"
elif env["ARCH"] == "arm64":
    env["AWS_ARCH"] = "aarch64"

# Set NODE_PATH
env["RSTUDIO_NODE_VERSION"] = os.getenv("RSTUDIO_NODE_VERSION")
env["RSTUDIO_NODE_PATH"] = "/opt/rstudio-tools/dependencies/common/node/{}/bin".format(
    env["RSTUDIO_NODE_VERSION"]
)

# Set GO_PATH
env["RSTUDIO_GO_PATH"] = "/opt/rstudio-tools/dependencies/common/overlay/go/bin"

# iterate through containers folder and set .env file for each container
for container in os.listdir(".devcontainer/containers"):
    if os.path.isdir(".devcontainer/containers/{}".format(container)):
        with open(
            ".devcontainer/containers/{}/.env".format(container), "w"
        ) as env_file:
            for key, value in env.items():
                env_file.write("{}={}\n".format(key, value))
