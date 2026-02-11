#!/usr/bin/env python3
"""
Update admin guide files for a new release.

This script updates:
1. docs/server/admin/upgrade/upgrade.qmd - Adds upgrade section for new version (if upgrade instructions exist)
2. docs/server/admin/integration/launcher-slurm.qmd - Updates PWB_VERSION
"""

import argparse
import re
import sys
from pathlib import Path
from typing import Optional, Tuple

# The repository checkout path (current directory since we checkout directly)
REPO_PATH = '.'

# Paths to admin guide files (relative to repo root)
UPGRADE_PROCEDURES_PATH = "docs/server/admin/upgrade/upgrade.qmd"
SLURM_INTEGRATION_PATH = "docs/server/admin/integration/launcher-slurm.qmd"

# Template for NEWS file path
NEWS_FILE_PATH_TEMPLATE = "version/news/NEWS-{short_release}-{current_release_branch}.md"

# Template for upgrade procedures section (with content)
UPGRADE_PROCEDURES_TEMPLATE = """::: {{.callout-note collapse="true" appearance="simple"}}
## {short_release}
{upgrade_instructions}
:::

"""

# Marker for inserting upgrade procedures
UPGRADE_PROCEDURES_MARKER = '<!--# Do not delete this comment: Automatic Release Scripts add upgrade steps here -->'


def short_version(release: str) -> str:
    version = release.split('.pro')[0]
    version = version.split('+')[0]
    return version


def file_version(release: str) -> str:
    return release.replace('+', '-')


def extract_upgrade_instructions(news_content: str) -> Optional[str]:
    upgrade_section_match = re.search(
        r'^### Upgrade Instructions[ \t]*\n(.*?)(?=^### |\Z)',
        news_content,
        re.DOTALL | re.MULTILINE
    )

    if not upgrade_section_match:
        return None

    upgrade_section = upgrade_section_match.group(1)
    
    workbench_match = re.search(
        r'^#### Posit Workbench[ \t]*\n(.*?)(?=^#### |\Z)',
        upgrade_section,
        re.DOTALL | re.MULTILINE
    )

    if not workbench_match:
        return None

    content = workbench_match.group(1).strip()

    if not content or content == '-' or all(line.strip() in ('', '-') for line in content.split('\n')):
        return None

    return content


def insert_before(content: str, marker: str, to_insert: str) -> str:
    idx = content.find(marker)
    if idx == -1:
        raise ValueError(f"Marker not found in content: {marker[:50]}...")

    return content[:idx] + to_insert + content[idx:]


def update_upgrade_procedures(
    pro_version: str,
    current_release_branch: str,
    repo_root: Path
) -> Tuple[bool, str]:
    short_rel = short_version(pro_version)

    news_file_path = repo_root / NEWS_FILE_PATH_TEMPLATE.format(
        short_release=short_rel,
        current_release_branch=current_release_branch
    )

    if not news_file_path.exists():
        return True, f"NEWS file not found ({news_file_path}), skipping upgrade procedures"

    news_content = news_file_path.read_text()
    upgrade_instructions = extract_upgrade_instructions(news_content)

    if not upgrade_instructions:
        return True, "No upgrade instructions found in NEWS file, skipping upgrade procedures section"

    file_path = repo_root / UPGRADE_PROCEDURES_PATH

    if not file_path.exists():
        return False, f"Upgrade procedures file not found: {file_path}"

    contents = file_path.read_text()

    to_add = UPGRADE_PROCEDURES_TEMPLATE.format(
        short_release=short_rel,
        upgrade_instructions=upgrade_instructions
    )

    try:
        updated_contents = insert_before(contents, UPGRADE_PROCEDURES_MARKER, to_add)
    except ValueError as e:
        return False, str(e)

    file_path.write_text(updated_contents)

    return True, f"Updated {file_path} with upgrade instructions"


def update_slurm_integration(
    pro_version: str,
    repo_root: Path
) -> Tuple[bool, str]:
    file_path = repo_root / SLURM_INTEGRATION_PATH

    if not file_path.exists():
        return False, f"Slurm integration file not found: {file_path}"

    contents = file_path.read_text()

    pwb_version = file_version(pro_version)
    new_line = f"export PWB_VERSION={pwb_version}"

    updated_contents, count = re.subn(r"export PWB_VERSION=.*", new_line, contents)

    if count == 0:
        return False, "PWB_VERSION line not found in Slurm integration file"

    file_path.write_text(updated_contents)

    return True, f"Updated {file_path} (PWB_VERSION={pwb_version})"


def update_admin_guide(
    os_version: str,
    pro_version: str,
    current_release_branch: str,
    repo_root: Optional[Path] = None
) -> Tuple[bool, str]:
    if repo_root is None:
        repo_root = Path(REPO_PATH)

    if not repo_root.exists():
        return False, f"Repository path {repo_root} does not exist"

    messages = []

    success, message = update_upgrade_procedures(pro_version, current_release_branch, repo_root)
    if not success:
        return False, message
    messages.append(message)

    success, message = update_slurm_integration(pro_version, repo_root)
    if not success:
        return False, message
    messages.append(message)

    return True, "; ".join(messages)


def main():
    parser = argparse.ArgumentParser(
        description="Update admin guide files for a new release"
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
    parser.add_argument(
        "--current-release-branch",
        required=True,
        help="Release branch codename (e.g., apple-blossom)"
    )
    parser.add_argument(
        "--repo-root",
        default=".",
        help="Path to the repository root (default: current directory)"
    )

    args = parser.parse_args()

    print(f"OS Version: {args.os_version}")
    print(f"Pro Version: {args.pro_version}")
    print(f"Release Branch: {args.current_release_branch}")
    print(f"Repo Root: {args.repo_root}")

    success, message = update_admin_guide(
        args.os_version,
        args.pro_version,
        args.current_release_branch,
        repo_root=Path(args.repo_root)
    )

    if success:
        print(f"Success: {message}")
        return 0
    else:
        print(f"Error: {message}")
        return 1


if __name__ == "__main__":
    sys.exit(main())
