from curses import echo
import os
import sys
import requests
from configupdater import ConfigUpdater
from shutil import which
import uuid

args = sys.argv[1:]
if len(args) != 2:
    print("Usage: python install-pwb.py <os-arch> <branch-name>")
    sys.exit(1)
os_arch = args[0]
branch_name = args[1]
# replace x86_64 with amd64 on Ubuntu
os_arch = os_arch.replace("bionic", "focal")
if "jammy" in os_arch or "focal" in os_arch:
    os_arch = os_arch.replace("x86_64", "amd64")

# Generate launcher.pem and launcher.pub
# ensure /etc/rstudio exists
os.makedirs("/etc/rstudio", exist_ok=True)
os.system(
    "sudo openssl genpkey -algorithm RSA -out /etc/rstudio/launcher.pem -pkeyopt rsa_keygen_bits:2048"
)
os.system(
    "sudo openssl rsa -pubout -in /etc/rstudio/launcher.pem -out /etc/rstudio/launcher.pub"
)
os.system("sudo chmod 0600 /etc/rstudio/launcher.pem")

# Download most recent pwb installer for the specified branch and os-arch
pwb_json_url = "https://dailies.rstudio.com/rstudio/{}/index.json".format(branch_name)
# deepcode ignore Ssrf: branch_name is not user input, it is passed in as an argument from the Dockerfile.
pwb_json = requests.get(pwb_json_url).json()
installer_url = pwb_json["workbench"]["platforms"][os_arch]["link"]
# deepcode ignore Ssrf: The installer URL comes from a trusted source.
installer = requests.get(installer_url)
filename = os.path.basename(installer_url)
with open("/tmp/{}".format(filename), "wb") as f:
    f.write(installer.content)

apt = which("apt")
yum = which("yum")
zypper = which("zypper")

if apt is not None:
    os.system("sudo apt update")
    # deepcode ignore CommandInjection: filename comes from a trusted source
    os.system("sudo apt install -fy /tmp/{}".format(filename))
elif yum is not None:
    # deepcode ignore CommandInjection: filename comes from a trusted source
    os.system("sudo yum install -y /tmp/{}".format(filename))
elif zypper is not None:
    # deepcode ignore CommandInjection: filename comes from a trusted source
    os.system(
        "sudo zypper install --non-interactive --allow-unsigned-rpm  -y /tmp/{}".format(
            filename
        )
    )
else:
    print("Unsupported distribution")
    sys.exit(0)

# Update logging.conf
# does /etc/rstudio/logging.conf exist?
if os.path.exists("/etc/rstudio/logging.conf"):
    logging_config = ConfigUpdater()
    logging_config.read("/etc/rstudio/logging.conf")
    if logging_config.has_section("*"):
        logging_config["*"]["log-level"].value = "debug"
    else:
        logging_config.add_section("*")
        logging_config["*"]["log-level"] = "debug"
    logging_config.update_file()

# update rserver.conf
# does /etc/rstudio/rserver.conf exist?
if os.path.exists("/etc/rstudio/rserver.conf"):
    with open("/etc/rstudio/rserver.conf", "r+") as f:
        rserver_config = ConfigUpdater()
        # ConfigParser/ConfigUpdater needs a section header, so we get creative and add one temporarily, then remove it when writing the file back out
        rserver_config.read_string("[*]\n" + f.read())
        rserver_config["*"]["auth-minimum-user-id"] = "100"
        if os.getenv("GH_AUTH_PROXY", "") == "1":
            rserver_config["*"]["auth-proxy"] = "1"
            rserver_config["*"][
                "auth-proxy-sign-in-url"
            ] = "http://localhost:8787/login"
            rserver_config["*"][
                "auth-proxy-sign-out-url"
            ] = "http://localhost:8787/logout"
            rserver_config["*"]["auth-proxy-sign-in-delay"] = "2"
        f.seek(0)
        f.write(rserver_config.__str__().split("\n", 1)[1])

# if AUTH_MODE is oidc or saml, create user-provisioning-token file using a token know by the auth service
auth_service_token = "workbench-scim-api-token" if os.getenv("AUTH_MODE") in ["oidc", "saml"] else None
user_provisioning_token = os.getenv("USER_PROVISIONING_TOKEN", auth_service_token)
if user_provisioning_token:
    with open("/etc/rstudio/user-provisioning-token", "w") as f:
        f.write(user_provisioning_token)
    with open("/etc/rstudio/env-vars", "w") as f:
        f.write(
            "WORKBENCH_USER_SERVICE_AUTH_TOKEN_PATH=/etc/rstudio/user-provisioning-token\n"
        )

if os.getenv("AUTH_MODE") == "oidc":
    with open("/etc/rstudio/rserver.conf", "a+") as f:
        rserver_config = ConfigUpdater()
        rserver_config.read_string("[*]\n" + f.read())
        rserver_config["*"]["auth-openid"] = "1"
        rserver_config["*"]["auth-openid-issuer"] = "http://auth-server:9000/application/o/workbench-oidc/"
        rserver_config["*"]["auth-openid-scopes"] = "openid profile email groups"
        f.seek(0)
        f.write(rserver_config.__str__().split("\n", 1)[1])


    with open("/etc/rstudio/openid-client-secret", "w") as f:
        f.writelines([
            "client-id=workbench-oidc-client\n",
            "client-secret=workbench-oidc-secret\n",
        ])

elif os.getenv("AUTH_MODE") == 'saml':
    with open("/etc/rstudio/rserver.conf", "a+") as f:
        rserver_config = ConfigUpdater()
        rserver_config.read_string("[*]\n" + f.read())
        rserver_config["*"]["auth-saml"] = "1"
        rserver_config["*"]["auth-saml-metadata-url"] = "http://auth-server:9000/api/v3/providers/saml/5/metadata/?download"
        rserver_config["*"]["auth-saml-sp-attribute-groups"] = "Groups"
        f.seek(0)
        f.write(rserver_config.__str__().split("\n", 1)[1])

if os.getenv("USER_CREATION_ENABLED") == "1":
    with open("/etc/rstudio/rserver.conf", "a+") as f:
        rserver_config = ConfigUpdater()
        rserver_config.read_string("[*]\n" + f.read())
        rserver_config["*"]["user-provisioning-enabled"] = "1"
        rserver_config["*"]["user-provisioning-register-on-first-login"] = "1"
        f.seek(0)
        f.write(rserver_config.__str__().split("\n", 1)[1])

# update database.conf
if os.getenv("POSTGRES_USER"):
    if os.path.exists("/etc/rstudio/database.conf"):
        with open("/etc/rstudio/database.conf", "r+") as f:
            database_config = ConfigUpdater()
            database_config.read_string("[*]\n" + f.read())
            database_config["*"]["provider"] = "postgresql"
            database_config["*"]["host"] = "postgresql"
            database_config["*"]["port"] = "5432"
            database_config["*"]["username"] = os.getenv("POSTGRES_USER")
            database_config["*"]["password"] = os.getenv("POSTGRES_PASSWORD")
            f.seek(0)
            f.write(database_config.__str__().split("\n", 1)[1])

with open("/etc/rstudio/jupyter.conf", "w") as f:
    f.write(
        f"""jupyter-exe=/opt/python/{os.getenv("DEFAULT_PYTHON_VERSION")}/bin/jupyter
labs-enabled=1
default-session-cluster=Local
"""
    )

if os.getenv("KUBERNETES_API_URL"):
    image_tag = os.getenv("PWB_SESSION_IMAGE")
    with open("/etc/rstudio/launcher.conf", "a+") as f:
        f.write(
            """
[cluster]
name=Kubernetes
type=kubernetes
"""
        )

    with open("/etc/rstudio/launcher.kubernetes.conf", "a+") as f:
        launcher_kube_config = ConfigUpdater()
        launcher_kube_config.read_string("[*]\n" + f.read())
        launcher_kube_config["*"]["api-url"] = os.getenv("KUBERNETES_API_URL")
        launcher_kube_config["*"]["kubernetes-namespace"] = os.getenv(
            "KUBERNETES_NAMESPACE"
        )
        launcher_kube_config["*"]["auth-token"] = os.getenv("KUBERNETES_TOKEN")
        launcher_kube_config["*"]["verify-ssl-certs"] = "false"
        f.seek(0)
        f.write(launcher_kube_config.__str__().split("\n", 1)[1])

    with open("/etc/rstudio/launcher-mounts", "a+") as f:
        f.write(
            """
Cluster: Kubernetes
MountType: Host
Path: /home
MountPath: /home
"""
        )

    with open("/etc/rstudio/launcher.kubernetes.profiles.conf", "a+") as f:
        k8s_profiles = ConfigUpdater()
        k8s_profiles.read_string(f.read())
        if "*" not in k8s_profiles.sections():
            k8s_profiles.add_section("*")
        k8s_profiles["*"]["container-images"] = image_tag
        k8s_profiles["*"]["allow-unknown-images"] = "1"
        k8s_profiles["*"]["default-cpus"] = "1"
        k8s_profiles["*"]["default-mem-mb"] = "1024"
        f.seek(0)
        k8s_profiles.write(f)
    with open("/etc/rstudio/launcher.kubernetes.resources.conf", "a+") as f:
        k8s_resources = ConfigUpdater()
        k8s_resources.read_string(f.read())
        if "small" not in k8s_resources.sections():
            k8s_resources.add_section("small")
        k8s_resources["small"]["cpus"] = "1"
        k8s_resources["small"]["mem-mb"] = "1024"
        if "medium" not in k8s_resources.sections():
            k8s_resources.add_section("medium")
        k8s_resources["medium"]["cpus"] = "2"
        k8s_resources["medium"]["mem-mb"] = "2048"
        if "large" not in k8s_resources.sections():
            k8s_resources.add_section("large")
        k8s_resources["large"]["cpus"] = "4"
        k8s_resources["large"]["mem-mb"] = "4096"
        f.seek(0)
        k8s_resources.write(f)
    with open("/etc/rstudio/rserver.conf", "a+") as f:
        rserver_config = ConfigUpdater()
        rserver_config.read_string("[*]\n" + f.read())
        rserver_config["*"]["launcher-sessions-container-image"] = image_tag
        f.seek(0)
        f.write(rserver_config.__str__().split("\n", 1)[1])

if os.getenv("LMOD_MODULES"):
    lmodModules = os.getenv("LMOD_MODULES")
    lmodModules = lmodModules.split(",")

    # install lmod
    os.system("sudo apt install -y lmod")
    
    # create dummy lmod modules that just set an env variable
    for module in lmodModules:
        with open(f"/etc/lmod/modules/{module}.lua", "w") as f:
            f.write(
                f"""
whatis("Sets {module.upper()}_ENABLED to true")
setenv("{module.upper()}_ENABLED", "true")
""")
            
    # set modules-bin-path in rserver.conf
    with open("/etc/rstudio/rserver.conf", "a+") as f:
        rserver_config = ConfigUpdater()
        rserver_config.read_string("[*]\n" + f.read())
        rserver_config["*"]["modules-bin-path"] = "/usr/share/lmod/lmod/init/sh"
        rserver_config["*"]["r-versions-scan"] = 0
        f.seek(0)
        f.write(rserver_config.__str__().split("\n", 1)[1])

    
    # set r-versions for each module
    with open(f"/etc/rstudio/r-versions", "w") as f:
        for module in lmodModules:
                f.write(
                    f"""
Path: /opt/R/4.4.3/lib
Module: {module}

""")
                
if os.getenv("PACKAGE_MANAGER_URL"):
    package_manager_url = os.getenv("PACKAGE_MANAGER_URL")
    with open("/etc/rstudio/rserver.conf", "a+") as f:
        rserver_config = ConfigUpdater()
        rserver_config.read_string("[*]\n" + f.read())
        rserver_config["*"]["posit-package-manager-url"] = package_manager_url
        # this is the path to the API token file, which should be mounted in the container
        rserver_config["*"]["posit-package-manager-api-key-path"] = "/mnt/share/rstudio-package-manager/api.token"
        f.seek(0)
        f.write(rserver_config.__str__().split("\n", 1)[1])

if os.getenv("LOAD_BALANCING_ENABLED") == "1":
    # Update load-balancing-enabled in rserver.conf
    with open("/etc/rstudio/rserver.conf", "r+") as f:
        rserver_config = ConfigUpdater()
        rserver_config.read_string("[*]\n" + f.read())
        rserver_config["*"]["load-balancing-enabled"] = "1"
        f.seek(0)
        f.truncate()
        f.write(rserver_config.__str__().split("\n", 1)[1])

    # Bind launcher to all interfaces so other nodes can connect on port 5559
    with open("/etc/rstudio/launcher.conf", "r+") as f:
        launcher_config = ConfigUpdater()
        launcher_config.read_string(f.read())
        launcher_config["server"]["address"] = "0.0.0.0"
        f.seek(0)
        f.truncate()
        launcher_config.write(f)

    # Generate secure-cookie-key (identical across nodes since same image)
    with open("/etc/rstudio/secure-cookie-key", "w") as f:
        f.write(str(uuid.uuid4()))
    os.chmod("/etc/rstudio/secure-cookie-key", 0o600)

    # Create load-balancer config
    with open("/etc/rstudio/load-balancer", "w") as f:
        f.write("delete-node-on-exit=1\n")
