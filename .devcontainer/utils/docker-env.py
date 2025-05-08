import os
import sys
import tomllib
from setup_k8s import setup_k8s
from add_launch_configs import add_launch_configs

# Create .env file for docker-compose

# Read in the config.toml file if it exists
config = {}
if os.path.exists(".devcontainer/config.toml"):
    with open(".devcontainer/config.toml", 'rb') as config_file:
        config = tomllib.load(config_file)

env = {}
os_arch = sys.argv[1]

# Get the branch name from the release file make lowercase and replace spaces with -
with open('version/RELEASE') as release_file:
    branch_name = release_file.read().lower().replace(' ', '-')
    env['BRANCH_NAME'] = branch_name

env['EXTERNAL_WORKBENCH_PORT'] = "8787"
env['EXTERNAL_HOT_RELOAD_PORT'] = "4001"

dev_container = config.get("devcontainer")
if dev_container:
    container_prefix = dev_container.get("container-prefix")
    if container_prefix:
        env['CONTAINER_PREFIX'] = f"{container_prefix}-"
    workbench_port = dev_container.get("local-pwb-port")
    if workbench_port:
        env['EXTERNAL_WORKBENCH_PORT'] = workbench_port
    hot_reload_port = dev_container.get("hot-reload-port")
    if hot_reload_port:
        env['EXTERNAL_HOT_RELOAD_PORT'] = hot_reload_port
    add_launch_configurations = dev_container.get("add-launch-configurations", True)
    if add_launch_configurations:
        add_launch_configs()

env['AUTH_PROXY_SERVICE'] = "../docker-compose.yml"
env['GITHUB_AUTH_SERVICE'] = "../docker-compose.yml"
env['POSTGRES_SERVICE'] = "../docker-compose.yml"
env["EXTERNAL_PROXY_SERVICE"] = "../docker-compose.yml"
env['PACKAGE_MANAGER_SERVICE'] = "../docker-compose.yml"
auth = config.get("auth") 
if auth:
    proxy = auth.get("proxy")
    if proxy:
        env['GITHUB_AUTH_CLIENT_ID'] = proxy.get("github-client-id") or ""
        env['GITHUB_AUTH_CLIENT_SECRET'] = proxy.get("github-client-secret") or ""
        env['SESSION_SECRET'] = os.urandom(64).hex()
        env['AUTH_PROXY_SERVICE']="../auth-proxy/docker-compose.yml"
        env['GITHUB_AUTH_SERVICE']="../github-auth-server/docker-compose.yml"
        env['GH_AUTH_PROXY']="1"
        # Set something abritrarily high because we aren't going to use it.
        env['EXTERNAL_WORKBENCH_PORT'] = "60000"

userProvisioning = config.get("user-provisioning")
if userProvisioning:
    token = userProvisioning.get("token")
    if token:
        env['USER_PROVISIONING_TOKEN'] = token

db = config.get("db")
if db:
    driver = db.get("driver")
    if driver == "postgres":
        env['POSTGRES_SERVICE'] = "../postgres/docker-compose.yml"
        env['POSTGRES_USER'] = db.get("user") or "rstudio"
        env['POSTGRES_PASSWORD'] = db.get("password") or "rstudio"
        env['POSTGRES_DB'] = db.get("database") or "rstudio"

k8s = config.get("kubernetes")
if k8s and k8s.get("enabled"):
    setup_k8s(env, os_arch, branch_name)

lmod = config.get("lmod")
if lmod:
    env['LMOD_MODULES'] = ",".join(lmod.get("modules")) or "testmodule"

package_manager = config.get("package-manager")
if package_manager and package_manager.get('enabled'):
    env['PACKAGE_MANAGER_SERVICE'] = "../package-manager/docker-compose.yml"

# exit 1 if not 2 arguments
if len(sys.argv) != 2:
    print("Usage: {} <OS-ARCH>".format(sys.argv[0]))
    sys.exit(1)

# Check if current directory is either rstudio or rstudio-pro and exit otherwise using basename
if os.path.basename(os.getcwd()) not in ["rstudio", "rstudio-pro"]:
    print("Error: This script must be run from either the rstudio or rstudio-pro directory")
    sys.exit(1)

# Set OS-ARCH
env['OS_ARCH'] = os_arch
env['ARCH'] = env['OS_ARCH'].split('-')[1]

external_proxy = config.get("external-proxy")
if external_proxy:
    enabled = external_proxy.get("enabled")
    if enabled:
        env['EXTERNAL_PROXY_SERVICE'] = "../external-proxy/docker-compose.yml"
        env['HTTP_PROXY'] =f"http://{env['CONTAINER_PREFIX']}external_proxy-{env['OS_ARCH']}:3128"
        env['HTTPS_PROXY'] =f"http://{env['CONTAINER_PREFIX']}external_proxy-{env['OS_ARCH']}:3128"
        env['NO_PROXY'] = "localhost,172.0.0.0/8"

# Get the branch name from the release file make lowercase and replace spaces with -
with open('version/RELEASE') as release_file:
    env['BRANCH_NAME'] = release_file.read().lower().replace(' ', '-')

# Get username and set USERNAME variable
env['USERNAME'] = os.getlogin()
# Get USER_ID
env['UID'] = os.getuid()

# Set AWS_ARCH based on ARCH. x86_64 stays the same, arm64 becomes aarch64
if env['ARCH'] == "x86_64":
    env['AWS_ARCH'] = "x86_64"
elif env['ARCH'] == "arm64":
    env['AWS_ARCH'] = "aarch64"

# Set NODE_PATH
env['RSTUDIO_NODE_VERSION'] = os.getenv("RSTUDIO_NODE_VERSION")
env['RSTUDIO_NODE_PATH'] = "/opt/rstudio-tools/dependencies/common/node/{}/bin".format(env['RSTUDIO_NODE_VERSION'])

# Set GO_PATH
env['RSTUDIO_GO_PATH'] = "/opt/rstudio-tools/dependencies/common/overlay/go/bin"

# iterate through containers folder and set .env file for each container
for container in os.listdir(".devcontainer/containers"):
    if os.path.isdir(".devcontainer/containers/{}".format(container)):
        with open(".devcontainer/containers/{}/.env".format(container), "w") as env_file:
            for key, value in env.items():
                env_file.write("{}={}\n".format(key, value))
