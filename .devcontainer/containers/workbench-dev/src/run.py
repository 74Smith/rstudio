import os
import subprocess
import shutil
from configupdater import ConfigUpdater
from config import IniConfig

subprocess.run(["sudo", "chown", "-R", f"{os.environ.get('CONTAINER_USER')}:{os.environ.get('CONTAINER_USER')}", "/build"])

# for each file in /workspace/.devcontainer/conf, copy or merge it into the absolute path in the container
# For example, if /workspace/.devcontainer/conf/etc/rstudio/rserver.conf exists, copy it to /etc/rstudio/rserver.conf
# Support ini, json, yaml, and toml files
conf_dir = "/workspace/.devcontainer/conf"
# check if /workspace/.code-workspace exists
if os.path.exists("/workspace/.code-workspace"):
  conf_dir = "/workspace/rstudio-pro/.devcontainer/conf"
for root, dirs, files in os.walk(conf_dir):
  for file in files:
    file_path = os.path.join(root, file)
    rel_path = os.path.relpath(file_path, conf_dir)
    dest_path = os.path.join("/", rel_path)
    # make sure we own the destination file
    if os.path.exists(dest_path):
      subprocess.run(["sudo", "chown", f"{os.environ.get('CONTAINER_USER')}:{os.environ.get('CONTAINER_USER')}", dest_path])
    if os.path.exists(dest_path) and file.endswith(".conf") or file.endswith(".ini"):
      try:  
        src_config = IniConfig(file_path)
        dst_config = IniConfig(dest_path)
        dst_config.merge(src_config)
        dst_config.write()
      except Exception as e:
        print(f"Failed to merge {file_path} into {dest_path}: {e}")
        pass
    else:
      os.makedirs(os.path.dirname(dest_path), exist_ok=True)
      # make sure we own the destination directory
      subprocess.run(["sudo", "chown", f"{os.environ.get('CONTAINER_USER')}:{os.environ.get('CONTAINER_USER')}", os.path.dirname(dest_path)])
      try:
        shutil.copy(file_path, dest_path)
      except:
        print(f"Failed to copy {file_path} to {dest_path}")
        pass

if os.environ.get("HTTP_PROXY"):
  # Run the firewall setup script
  subprocess.run(["sudo", "/pwb/external-proxy-firewall.sh"])

supervisor = shutil.which("supervisord")

if supervisor is not None:
  subprocess.run(["sudo", supervisor, "-c", "/etc/supervisor/supervisord.conf"])
else:
  subprocess.run(["sleep", "infinity"])
