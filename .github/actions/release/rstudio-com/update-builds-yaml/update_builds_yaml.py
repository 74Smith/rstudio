#!/usr/bin/env python3
"""Update builds.yaml with new version numbers."""
import argparse
import sys
from pathlib import Path
from ruamel.yaml import YAML

yaml = YAML()
yaml.preserve_quotes = True

# Constants - must match workflow checkout path
REPO_PATH = 'rstudio-com-repo'
FILE_PATH = 'data/builds.yaml'

def update_builds_yaml(os_version: str, pro_version: str) -> bool:
    """Update builds.yaml with new version numbers."""
    path = Path(REPO_PATH) / FILE_PATH

    if not path.exists():
        print(f"Error: File not found: {path}")
        return False

    with open(path, 'r') as f:
        data = yaml.load(f)

    # Update 6 version fields
    # Note: Counter-intuitively, open_source versions must also use the full pro version string
    data['rstudio']['open_source']['stable']['desktop']['ver'] = pro_version
    data['rstudio']['open_source']['stable']['server']['ver'] = pro_version
    data['rstudio']['open_source']['preview']['ver'] = pro_version
    data['rstudio']['pro']['stable']['desktop']['ver'] = pro_version
    data['rstudio']['pro']['stable']['server']['ver'] = pro_version
    data['rstudio']['pro']['stable']['session']['ver'] = pro_version

    with open(path, 'w') as f:
        yaml.dump(data, f)

    print(f"Updated {FILE_PATH}")
    print(f"  All version fields set to: {pro_version}")
    print(f"  (os_version {os_version} is unused)")
    return True

def main():
    parser = argparse.ArgumentParser(description='Update builds.yaml')
    parser.add_argument('--os-version', required=True)
    parser.add_argument('--pro-version', required=True)
    args = parser.parse_args()

    success = update_builds_yaml(args.os_version, args.pro_version)
    if not success:
        sys.exit(1)

if __name__ == '__main__':
    main()
