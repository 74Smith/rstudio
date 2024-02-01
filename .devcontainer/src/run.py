import os
import subprocess
from shutil import which

is_pro = os.environ.get("IS_PRO") == "1"

subprocess.run(["sudo", "chown", "-R", f"{os.environ.get('USER')}:{os.environ.get('USER')}", "/build"])

supervisor = which("supervisord")

if is_pro and supervisor is not None:
  subprocess.run(["sudo", supervisor, "-c", "/etc/supervisor/supervisord.conf"])
else:
  subprocess.run(["sleep", "infinity"])
