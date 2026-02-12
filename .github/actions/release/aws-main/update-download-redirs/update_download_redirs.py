#!/usr/bin/env python3
"""
Update download2_redirects.json in aws-main for a release.
"""
import argparse
import json
import sys
from pathlib import Path

# Add release actions directory to path for version_utils import
sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from version_utils import parse_pro_version

# File path relative to aws-main repo root
REDIRECTS_FILE = 'download2_redirects.json'


def update_download_redirects(pro_version: str) -> bool:
    """
    Update download2_redirects.json with the new version.

    Args:
        pro_version: Pro version (e.g., 2026.01.0+392.pro5)

    Returns:
        True if file was updated successfully
    """
    redirects_path = Path(REDIRECTS_FILE)

    if not redirects_path.exists():
        print(f"Error: {REDIRECTS_FILE} does not exist")
        return False

    # Parse version using version_utils
    try:
        version = parse_pro_version(pro_version)
    except ValueError as e:
        print(f"Error parsing version: {e}")
        return False

    # Create new entry
    new_entry = {
        "workbench_version": version.short_version,
        "build_number": str(version.build_number),
        "pro_number": str(version.pro_number)
    }

    # Read existing JSON
    try:
        with redirects_path.open('r') as f:
            redirects = json.load(f)
    except json.JSONDecodeError as e:
        print(f"Error parsing JSON: {e}")
        return False
    except Exception as e:
        print(f"Error reading file: {e}")
        return False

    if not isinstance(redirects, list):
        print(f"Error: {REDIRECTS_FILE} must contain a JSON array")
        return False

    # Prepend new entry
    redirects.insert(0, new_entry)

    # Write back to file with proper formatting
    try:
        with redirects_path.open('w') as f:
            json.dump(redirects, f, indent=2)
            f.write('\n')  # Add trailing newline
        print(f"✓ Updated {REDIRECTS_FILE}")
        print(f"  Added entry: {new_entry}")
    except Exception as e:
        print(f"Error writing file: {e}")
        return False

    return True


def main():
    parser = argparse.ArgumentParser(description="Update download2_redirects.json for release")
    parser.add_argument("--pro-version", required=True, help="Pro version (e.g., 2026.01.0+392.pro5)")

    args = parser.parse_args()

    success = update_download_redirects(args.pro_version)

    if not success:
        sys.exit(1)


if __name__ == "__main__":
    main()
