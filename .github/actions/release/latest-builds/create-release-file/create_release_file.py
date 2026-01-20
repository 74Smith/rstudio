#!/usr/bin/env python3
"""
Create a release file for the latest-builds Hugo site.
"""
import argparse
import sys
from datetime import date
from pathlib import Path

# Add parent directories to path for imports
sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from version_utils import parse_pro_version, validate_branch_name

# Constants
REPO_PATH = 'latest-builds-repo'

RELEASE_FILE_TEMPLATE = """---
version: {release}
docs_version: {short_release}
date: {release_date}
type: release
---

https://docs.posit.co/ide/news/#rstudio-{short_release}
"""


def create_release_file(pro_version: str, current_release_branch: str) -> None:
    """
    Create a release file in the latest-builds repository.

    Args:
        pro_version: RStudio Pro version (e.g., "2026.01.0+392.pro5")
        current_release_branch: Current release branch name (lowercase with hyphens, e.g., "cherry-blossom")

    Raises:
        ValueError: If pro_version or current_release_branch are invalid
    """
    # Validate inputs to prevent path traversal
    version_info = parse_pro_version(pro_version)
    validated_branch_name = validate_branch_name(current_release_branch)

    short_release = version_info.short_version

    # Create the release file path using validated inputs
    release_dir = Path(REPO_PATH) / "content" / "rstudio" / validated_branch_name / "release"
    release_dir.mkdir(parents=True, exist_ok=True)

    release_file = release_dir / f"{version_info.full_version}.md"

    # Create the release file content
    release_contents = RELEASE_FILE_TEMPLATE.format(
        release=version_info.full_version,
        short_release=short_release,
        release_date=date.today().isoformat() + "T00:00:00+0000"
    )

    # Write the file
    with open(release_file, "w") as f:
        f.write(release_contents)

    print(f"Created release file: {release_file}")
    print(f"\nFile contents:\n{release_contents}")


def main():
    parser = argparse.ArgumentParser(description="Create a release file for latest-builds")
    parser.add_argument("--pro-version", required=True, help="RStudio Pro version")
    parser.add_argument("--current-release-branch", required=True, help="Current release branch name (lowercase with hyphens)")

    args = parser.parse_args()

    create_release_file(args.pro_version, args.current_release_branch)


if __name__ == "__main__":
    main()
