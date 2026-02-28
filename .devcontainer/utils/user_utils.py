import os
import pwd
import sys


def get_username() -> str:
    try:
        return os.getlogin()
    except OSError:
        name = os.environ.get("USER") or os.environ.get("LOGNAME")
        if not name:
            try:
                name = pwd.getpwuid(os.getuid()).pw_name
            except KeyError:
                sys.exit(f"Error: Cannot determine username for UID {os.getuid()}")
        return name
