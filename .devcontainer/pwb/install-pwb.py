#!/usr/bin/python

import os
import time
import sys
import requests
from configupdater import ConfigUpdater

# get IS_PRO env variable
is_pro = os.environ.get("IS_PRO", "false")
if not is_pro:
    print("Running Workbench is not supported in OS")
    sys.exit(0)

args = sys.argv[1:]
if len(args) != 2:
    print("Usage: python install-pwb.py <os-arch> <branch-name>")
    sys.exit(1)
os_arch = args[0]
branch_name = args[1]
# replace x86_64 with amd64
os_arch = os_arch.replace("x86_64", "amd64")

# Generate launcher.pem and launcher.pub
# ensure /etc/rstudio exists
os.makedirs("/etc/rstudio", exist_ok=True)
os.system("sudo openssl genpkey -algorithm RSA -out /etc/rstudio/launcher.pem -pkeyopt rsa_keygen_bits:2048")
os.system("sudo openssl rsa -pubout -in /etc/rstudio/launcher.pem -out /etc/rstudio/launcher.pub")
os.system("sudo chmod 0600 /etc/rstudio/launcher.pem")

# Download most recent pwb installer for the specified branch and os-arch
pwb_json_url = f"https://dailies.rstudio.com/rstudio/{branch_name}/index.json"
pwb_json = requests.get(pwb_json_url).json()
installer_url = pwb_json["workbench"]["platforms"][os_arch]["link"]
installer = requests.get(installer_url)
filename = os.path.basename(installer_url)
with open(f"/tmp/{filename}", "wb") as f:
    f.write(installer.content)

# get distribution name from /etc/*-release
distro = os.popen("cat /etc/*-release | grep -oP '(?<=^ID=).+'").read().strip()

if distro == "ubuntu" or distro == "debian":
    os.system(f"sudo apt update")
    os.system(f"sudo apt install -fy /tmp/{filename}")
elif distro == "fedora" or distro == "centos" or distro == "rhel" or distro == "redhat " or distro == "amzn":
    os.system(f"sudo yum install -y /tmp/{filename}")
elif distro == "opensuse-leap" or distro == "sles" or distro == "opensuse":
    os.system(f"sudo zypper install -y /tmp/{filename}")

# Update logging.conf
logging_config = ConfigUpdater()
logging_config.read("/etc/rstudio/logging.conf")
if logging_config.has_section("*"):
    logging_config["*"]["log-level"].value = "debug"
else:
    logging_config.add_section("*")
    logging_config["*"]["log-level"] = "debug"
logging_config.update_file()

# update rserver.conf
with open ("/etc/rstudio/rserver.conf", "r+") as f:
  rserver_config = ConfigUpdater()
  # ConfigParser/ConfigUpdater needs a section header, so we get creative and add one temporarily, then remove it when writing the file back out
  rserver_config.read_string("[*]\n" + f.read())
  rserver_config["*"]["auth-minimum-user-id"] = "100"
  f.seek(0)
  f.write(rserver_config.__str__().split("\n", 1)[1])
