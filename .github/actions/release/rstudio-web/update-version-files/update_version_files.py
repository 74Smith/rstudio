#!/usr/bin/env python3
import argparse
import sys
from pathlib import Path
from typing import Dict

# Constants
REPO_PATH = 'rstudio-web'


def update_version_files(
    os_version: str,
    pro_version: str
) -> bool:
    repo_path = Path(REPO_PATH)

    files_to_update: Dict[str, str] = {
        "web/rstudio.org/site/links/active.ver.html": os_version,
        "web/rstudio.org/site/links/active.pro.ver.html": pro_version,
        "web/rstudio.org/site/links/passive.ver": os_version,
        "web/rstudio.org/site/links/passive.pro.ver": pro_version,
    }

    if not repo_path.exists():
        print(f"Error: Repository path {repo_path} does not exist")
        return False

    missing_files = []
    for file_path_str in files_to_update.keys():
        file_path = repo_path / file_path_str
        if not file_path.exists():
            missing_files.append(file_path_str)

    if missing_files:
        print("Error: The following expected files do not exist:")
        for missing_file in missing_files:
            print(f"  - {missing_file}")
        print("\nThe rstudio-web repository may not be in the expected state.")
        return False

    for file_path_str, version in files_to_update.items():
        file_path = repo_path / file_path_str
        
        try:
            file_path.write_text(f"{version}\n")
            print(f"✓ Updated {file_path_str} with {version}")
        except Exception as e:
            print(f"Error updating {file_path_str}: {e}")
            return False

    print("\nAll version files updated successfully")
    return True


def main():
    """Main entry point for the script."""
    parser = argparse.ArgumentParser(
        description="Update version files in rstudio-web for release"
    )
    parser.add_argument(
        "--os-version",
        required=True,
        help="OS version (e.g., 2026.01.0+392)"
    )
    parser.add_argument(
        "--pro-version",
        required=True,
        help="Pro version (e.g., 2026.01.0+392.pro5)"
    )

    args = parser.parse_args()

    success = update_version_files(args.os_version, args.pro_version)

    if not success:
        sys.exit(1)


if __name__ == "__main__":
    main()
