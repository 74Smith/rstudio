import os
import sys
import subprocess
from shutil import which

args = sys.argv[1:]
if len(args) != 2:
    print("Usage: python install-dev-tools.py <os-arch> <branch-name>")
    sys.exit(1)
os_arch = args[0]
branch_name = args[1]

apt_os = ["jammy", "focal", "bionic"]
yum_os = ["centos7", "rhel8", "rhel9"]
zypper_os = ["opensuse15"]

# install dev tools
apt = which("apt")
yum = which("yum")
zypper = which("zypper")

node_path = os.getenv("RSTUDIO_NODE_PATH")
if node_path:
    print(f"Using RSTUDIO_NODE_PATH: {node_path} to install npm dev tools")
    os.environ["PATH"] = f"{os.environ['PATH']}:{node_path}"

npm = which("npm")
node = which("node")
if node is None:
    print("node not found in PATH, npm package installation may fail")

apt_deps = [
    "vim",
    "sqlite3",
    "postgresql-client",
    "tini",
]
yum_deps = ["vim", "sqlite", "postgresql", "tini"]
zypper_deps = ["vim", "sqlite3", "postgresql", "tini"]
npm_deps = ["@anthropic-ai/claude-code", "vsce"]

if apt is not None:
    if any(os in os_arch for os in apt_os):
        os.system("sudo apt update")
        os.system(f"sudo apt install -y {' '.join(apt_deps)}")
elif yum is not None:
    if any(os in os_arch for os in yum_os):
        os.system(f"sudo yum install -y {' '.join(yum_deps)}")
elif zypper is not None:
    if any(os in os_arch for os in zypper_os):
        os.system(f"sudo zypper install -y {' '.join(zypper_deps)}")
    if os.path.exists("/tini") and not os.path.exists("/bin/tini"):
        os.system("sudo ln -s /tini /bin/tini")

if npm is not None:
    os.system(f"{npm} install -g {' '.join(npm_deps)}")
else:
    print("npm not found, skipping npm package installation")
