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

if os.environ.get("LOAD_BALANCING_ENABLED") == "1":
  container_prefix = os.environ.get("CONTAINER_PREFIX", "")
  os_arch = os.environ.get("OS_ARCH", "")
  node2_container = f"{container_prefix}workbench-node2-{os_arch}"
  node2_script = f"""#!/bin/bash
NODE2_CONTAINER="{node2_container}"

if [ $# -eq 0 ]; then
    sudo /opt/docker/docker exec -it "$NODE2_CONTAINER" bash
elif [ "$1" = "sync" ]; then
    echo "Syncing /usr/lib/rstudio-server to $NODE2_CONTAINER..."
    sudo tar cf - -C / usr/lib/rstudio-server | sudo /opt/docker/docker exec -i "$NODE2_CONTAINER" tar xf - -C /
    echo "Syncing /etc/rstudio to $NODE2_CONTAINER..."
    sudo tar cf - -C / etc/rstudio | sudo /opt/docker/docker exec -i "$NODE2_CONTAINER" tar xf - -C /
    echo "Syncing complete!"
elif [ "$1" = "restart" ]; then
    sudo /opt/docker/docker exec "$NODE2_CONTAINER" supervisorctl restart all
elif [ "$1" = "status" ]; then
    sudo /opt/docker/docker exec "$NODE2_CONTAINER" supervisorctl status
elif [ "$1" = "stop" ]; then
    sudo /opt/docker/docker exec "$NODE2_CONTAINER" supervisorctl stop all
elif [ "$1" = "start" ]; then
    sudo /opt/docker/docker exec "$NODE2_CONTAINER" supervisorctl start all
elif [ "$1" = "bash" ]; then
    sudo /opt/docker/docker exec -it "$NODE2_CONTAINER" bash
else
    sudo /opt/docker/docker exec "$NODE2_CONTAINER" "$@"
fi
"""
  with open("/tmp/node2", "w") as f:
    f.write(node2_script)
  subprocess.run(["sudo", "install", "-m", "0755", "/tmp/node2", "/usr/local/bin/node2"])

if os.environ.get("HTTP_PROXY"):
  # Run the firewall setup script
  subprocess.run(["sudo", "/pwb/external-proxy-firewall.sh"])

if os.environ.get("LOAD_BALANCING_ENABLED") == "1":
  docker = "/opt/docker/docker"
  pg_container = f"{container_prefix}postgresql-{os_arch}"
  pg_user = os.environ.get("POSTGRES_USER", "rstudio")
  pg_db = os.environ.get("POSTGRES_DB", "rstudio")
  # Wait for PostgreSQL to be ready, then wipe the database to clear stale cluster keys
  subprocess.run(["sudo", docker, "exec", pg_container,
    "bash", "-c", f"until pg_isready -U {pg_user}; do sleep 1; done"],
    timeout=60)
  subprocess.run(["sudo", docker, "exec", pg_container,
    "dropdb", "-U", pg_user, "--if-exists", pg_db])
  subprocess.run(["sudo", docker, "exec", pg_container,
    "createdb", "-U", pg_user, pg_db])

supervisor = shutil.which("supervisord")

subprocess.run(["sudo", supervisor, "-c", "/etc/supervisor/supervisord.conf"])
subprocess.run(["sleep", "infinity"])
