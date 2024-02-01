import os
import subprocess

is_pro = os.environ.get("IS_PRO") == "1"

subprocess.run(["sudo", "chown", "-R", f"{os.environ.get('USER')}:{os.environ.get('USER')}", "/build"])

if is_pro:
  subprocess.run(["sudo", "/usr/local/bin/supervisord", "-c", "/etc/supervisor/supervisord.conf"])
else:
  subprocess.run(["sleep", "infinity"])
