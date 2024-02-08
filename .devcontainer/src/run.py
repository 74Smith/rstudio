import os
import subprocess
import shutil
from configupdater import ConfigUpdater
from config import IniConfig

subprocess.run(["sudo", "chown", "-R", f"{os.environ.get('USER')}:{os.environ.get('USER')}", "/build"])

# for each file in /workspace/.devcontainer/conf, copy or merge it into the absolute path in the container
# For example, if /workspace/.devcontainer/conf/etc/rstudio/rserver.conf exists, copy it to /etc/rstudio/rserver.conf
# Support ini, json, yaml, and toml files
conf_dir = "/workspace/.devcontainer/conf"
for root, dirs, files in os.walk(conf_dir):
  for file in files:
    file_path = os.path.join(root, file)
    rel_path = os.path.relpath(file_path, conf_dir)
    dest_path = os.path.join("/", rel_path)
    if not os.path.exists(dest_path):
      os.makedirs(os.path.dirname(dest_path), exist_ok=True)
      try:
        shutil.copy(file_path, dest_path)
      except:
        print(f"Failed to copy {file_path} to {dest_path}")
        pass
    elif file.endswith(".conf") or file.endswith(".ini"):
      try:  
        src_config = IniConfig(file_path)
        dst_config = IniConfig(dest_path)
        dst_config.merge(src_config)
        dst_config.write()
      except Exception as e:
        print(f"Failed to merge {file_path} into {dest_path}: {e}")
        pass

supervisor = shutil.which("supervisord")

if supervisor is not None:
  subprocess.run(["sudo", supervisor, "-c", "/etc/supervisor/supervisord.conf"])
else:
  subprocess.run(["sleep", "infinity"])
