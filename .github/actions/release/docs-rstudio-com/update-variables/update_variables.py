#!/usr/bin/env python3
import argparse
import sys
from pathlib import Path
import yaml

# Add parent directory to path for imports when running as a script
sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from version_utils import parse_pro_version

# Constants
TARGET_DIR = 'docs-repo'
FILE_PATH = '_variables.yml'

def main():
    parser = argparse.ArgumentParser(
        description='Update _variables.yml with RStudio Pro version'
    )
    parser.add_argument(
        '--pro-version',
        required=True,
        help='RStudio Pro version (format: YYYY.MM.P+BBB.proN, e.g., 2026.01.0+392.pro5)'
    )

    args = parser.parse_args()

    path = Path(TARGET_DIR) / FILE_PATH
    if not path.exists():
        print(f"Error: File not found: {path}")
        return 1

    # Parse version components
    try:
        version_info = parse_pro_version(args.pro_version)
    except ValueError as e:
        print(f"Error: {e}")
        return 1

    # Read and parse YAML
    with open(path, 'r') as f:
        data = yaml.safe_load(f)

    # Update the rsp section
    if 'rsp' not in data:
        data['rsp'] = {}

    data['rsp']['fileversion'] = version_info.file_version
    data['rsp']['version'] = version_info.full_version
    data['rsp']['versionNumber'] = version_info.short_version

    # Write back to file
    with open(path, 'w') as f:
        yaml.dump(data, f, indent=2, default_flow_style=False, sort_keys=False)

    print(f"Updated {FILE_PATH}")
    print(f"  fileversion: {version_info.file_version}")
    print(f"  version: {version_info.full_version}")
    print(f"  versionNumber: {version_info.short_version}")

    return 0


if __name__ == '__main__':
    sys.exit(main())
