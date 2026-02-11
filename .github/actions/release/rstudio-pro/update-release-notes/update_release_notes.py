#!/usr/bin/env python3
"""
Update docs/news/index.qmd with release notes from the NEWS file.

This script:
1. Reads the NEWS file from version/news/NEWS-{version}-{branch}.md
2. Formats the content for the release notes page
3. Inserts it into docs/news/index.qmd after the introduction section
"""

import argparse
import sys
from datetime import date
from pathlib import Path
from typing import Optional, Tuple

# The repository checkout path (current directory since we checkout directly)
REPO_PATH = '.'

# Path to the release notes file (relative to repo root)
RELEASE_NOTES_PATH = "docs/news/index.qmd"

# Template for the NEWS file path
NEWS_FILE_PATH_TEMPLATE = "version/news/NEWS-{short_release}-{current_release_branch}.md"

# Template for the release notes section to insert
RELEASE_NOTES_TEMPLATE = """
## {short_release} {{#rstudio-{short_release}}}

| **"{pretty_branch_name}"** | Date: {release_date}

{news}"""

# Marker after which to insert new release notes
INSERTION_MARKER = 'This page provides the release notes associated with each release of RStudio and Posit Workbench. Please contact customer support (<a href="mailto:support@posit.co">support@posit.co</a>) for questions about the described changes.\n'


def short_version(release: str) -> str:
    version = release.split('.pro')[0]
    version = version.split('+')[0]
    return version


def flower_name_pretty(branch_name: str) -> str:
    return ' '.join(word.capitalize() for word in branch_name.split('-'))


def extract_news_content(news_file_contents: str) -> str:
    parts = news_file_contents.split("Release Notes\n\n", 1)
    if len(parts) > 1:
        return parts[1]
    parts = news_file_contents.split("\n\n", 1)
    if len(parts) > 1:
        return parts[1]
    return news_file_contents


def insert_after(content: str, marker: str, to_insert: str) -> str:
    idx = content.find(marker)
    if idx == -1:
        raise ValueError(f"Marker not found in content: {marker[:50]}...")

    insert_pos = idx + len(marker)
    return content[:insert_pos] + to_insert + content[insert_pos:]


def release_notes_exist(release_notes_contents: str, short_release: str) -> bool:
    header = f"## {short_release} {{#rstudio-{short_release}}}"
    return header in release_notes_contents


def update_release_notes(
    os_version: str,
    pro_version: str,
    current_release_branch: str,
    repo_root: Optional[Path] = None
) -> Tuple[bool, str]:
    if repo_root is None:
        repo_root = Path(REPO_PATH)

    if not repo_root.exists():
        return False, f"Repository path {repo_root} does not exist"

    release_notes_path = repo_root / RELEASE_NOTES_PATH

    short_rel = short_version(pro_version)

    news_file_path = repo_root / NEWS_FILE_PATH_TEMPLATE.format(
        short_release=short_rel,
        current_release_branch=current_release_branch
    )
    if current_release_branch == "main":
        print("Using 'main' branch. Path to news is .github/NEWS.md")
        news_file_path = repo_root / ".github/NEWS.md"


    if not release_notes_path.exists():
        return False, f"Release notes file not found: {release_notes_path}"

    release_notes_contents = release_notes_path.read_text()

    if release_notes_exist(release_notes_contents, short_rel):
        return True, f"Release notes for {short_rel} already exist, skipping"

    if not news_file_path.exists():
        return False, f"NEWS file not found: {news_file_path}"

    news_file_contents = news_file_path.read_text()
    news_content = extract_news_content(news_file_contents)

    to_add = RELEASE_NOTES_TEMPLATE.format(
        short_release=short_rel,
        pretty_branch_name=flower_name_pretty(current_release_branch),
        release_date=date.today(),
        news=news_content
    )

    try:
        updated_contents = insert_after(release_notes_contents, INSERTION_MARKER, to_add)
    except ValueError as e:
        return False, str(e)

    release_notes_path.write_text(updated_contents)

    return True, f"Updated {release_notes_path}"


def main():
    parser = argparse.ArgumentParser(
        description="Update release notes in docs/news/index.qmd"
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
        help="Current release branch name (e.g., apple-blossom)"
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

    success, message = update_release_notes(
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
