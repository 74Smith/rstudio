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

apt_deps = [
    "vim",
    "sqlite3",
    "postgresql-client",
]
yum_deps = ["vim", "sqlite", "postgresql"]
zypper_deps = ["vim", "sqlite3", "postgresql"]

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
