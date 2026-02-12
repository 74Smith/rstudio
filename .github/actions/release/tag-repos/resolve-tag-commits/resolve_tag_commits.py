#!/usr/bin/env python3
"""
Resolve the Pro and OS commit SHAs for tagging a release.

Looks up the Pro SHA from the latest-builds repository build files,
then reads upstream/VERSION from rstudio-pro at that SHA to get the OS SHA.
"""
import argparse
import base64
import os
import sys
from pathlib import Path

import requests

# Add parent directories to path for imports
sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from version_utils import parse_pro_version, validate_branch_name

GITHUB_API = "https://api.github.com"


def _github_headers():
    """Return authorization headers using GITHUB_TOKEN env var."""
    token = os.environ.get("GITHUB_TOKEN", "")
    headers = {"Accept": "application/vnd.github.v3+json"}
    if token:
        headers["Authorization"] = f"token {token}"
    return headers


def derive_versions(pro_version: str):
    """
    Derive all version components from a Pro version string.

    Returns:
        Tuple of (os_version, pro_tag, os_tag, build_filename)
    """
    v = parse_pro_version(pro_version)
    os_version = f"{v.short_version}+{v.build_number}"
    pro_tag = f"v{v.full_version}"
    os_tag = f"v{os_version}"
    # Build filename: replace . and + with - (e.g., 2026-01-0-392-pro5)
    build_filename = v.full_version.replace(".", "-").replace("+", "-")
    return os_version, pro_tag, os_tag, build_filename


def resolve_pro_sha(current_release_branch: str, build_filename: str) -> str:
    """
    Resolve the Pro commit SHA from latest-builds build files.

    Searches platform directories under content/rstudio/{branch}/workbench/
    in the rstudio/latest-builds repo for a matching build .md file,
    then extracts the commit SHA from its YAML frontmatter.

    Args:
        current_release_branch: Validated release branch name
        build_filename: Sanitized build filename (without .md extension)

    Returns:
        The Pro commit SHA

    Raises:
        RuntimeError: If the build file cannot be found or has no commit field
    """
    headers = _github_headers()
    workbench_path = f"content/rstudio/{current_release_branch}/workbench"

    # List platform directories under workbench/
    url = f"{GITHUB_API}/repos/rstudio/latest-builds/contents/{workbench_path}"
    resp = requests.get(url, headers=headers)
    resp.raise_for_status()

    platforms = [item["name"] for item in resp.json() if item["type"] == "dir"]
    if not platforms:
        raise RuntimeError(
            f"No platform directories found under {workbench_path}/"
        )

    print(f"Found platforms: {', '.join(platforms)}")

    # Search each platform for the build file
    for platform in platforms:
        file_path = f"{workbench_path}/{platform}/{build_filename}.md"
        file_url = f"{GITHUB_API}/repos/rstudio/latest-builds/contents/{file_path}"
        print(f"Trying {file_path}...")

        resp = requests.get(file_url, headers=headers)
        if resp.status_code == 404:
            continue

        resp.raise_for_status()
        content_b64 = resp.json().get("content", "")
        if not content_b64:
            continue

        content = base64.b64decode(content_b64).decode("utf-8")

        # Extract commit field from YAML frontmatter
        for line in content.splitlines():
            if line.startswith("commit:"):
                sha = line.split(":", 1)[1].strip().strip('"').strip("'")
                if sha:
                    print(f"Found Pro SHA: {sha} in {file_path}")
                    return sha
                raise RuntimeError(
                    f"Empty commit field in {file_path}"
                )

    raise RuntimeError(
        f"Could not find build file {build_filename}.md in any platform "
        f"directory under {workbench_path}/. "
        f"Searched platforms: {', '.join(platforms)}"
    )


def resolve_os_sha(pro_sha: str) -> str:
    """
    Resolve the OS commit SHA by reading upstream/VERSION from rstudio-pro.

    Args:
        pro_sha: The Pro commit SHA to read upstream/VERSION from

    Returns:
        The OS commit SHA

    Raises:
        RuntimeError: If upstream/VERSION cannot be read or is empty
    """
    headers = _github_headers()
    url = (
        f"{GITHUB_API}/repos/rstudio/rstudio-pro/contents/upstream/VERSION"
        f"?ref={pro_sha}"
    )

    resp = requests.get(url, headers=headers)
    resp.raise_for_status()

    content_b64 = resp.json().get("content", "")
    if not content_b64:
        raise RuntimeError(
            f"Could not read upstream/VERSION from rstudio-pro at commit {pro_sha}"
        )

    os_sha = base64.b64decode(content_b64).decode("utf-8").strip()
    if not os_sha:
        raise RuntimeError(
            f"upstream/VERSION is empty at commit {pro_sha}"
        )

    print(f"Found OS SHA: {os_sha}")
    return os_sha


def resolve_tag_commits(pro_version: str, current_release_branch: str):
    """
    Resolve both Pro and OS commit SHAs for tagging.

    Args:
        pro_version: RStudio Pro version (e.g., "2026.01.0+392.pro5")
        current_release_branch: Release branch name (e.g., "cherry-blossom")

    Returns:
        Tuple of (pro_sha, os_sha, pro_tag, os_tag)
    """
    validated_branch = validate_branch_name(current_release_branch)
    os_version, pro_tag, os_tag, build_filename = derive_versions(pro_version)

    print(f"Pro version: {pro_version}")
    print(f"OS version: {os_version}")
    print(f"Pro tag: {pro_tag}")
    print(f"OS tag: {os_tag}")
    print(f"Build filename: {build_filename}")

    pro_sha = resolve_pro_sha(validated_branch, build_filename)
    os_sha = resolve_os_sha(pro_sha)

    return pro_sha, os_sha, pro_tag, os_tag


def write_github_output(pro_sha, os_sha, pro_tag, os_tag):
    """Write outputs to $GITHUB_OUTPUT file."""
    output_file = os.environ.get("GITHUB_OUTPUT", "")
    if not output_file:
        print("GITHUB_OUTPUT not set, skipping output file write")
        return

    with open(output_file, "a") as f:
        f.write(f"pro-sha={pro_sha}\n")
        f.write(f"os-sha={os_sha}\n")
        f.write(f"pro-tag={pro_tag}\n")
        f.write(f"os-tag={os_tag}\n")


def main():
    parser = argparse.ArgumentParser(
        description="Resolve Pro and OS commit SHAs for tagging a release"
    )
    parser.add_argument(
        "--pro-version",
        required=True,
        help="RStudio Pro version (e.g., 2026.01.0+392.pro5)",
    )
    parser.add_argument(
        "--current-release-branch",
        required=True,
        help="Release branch name (lowercase with hyphens, e.g., cherry-blossom)",
    )
    args = parser.parse_args()

    pro_sha, os_sha, pro_tag, os_tag = resolve_tag_commits(
        args.pro_version, args.current_release_branch
    )
    write_github_output(pro_sha, os_sha, pro_tag, os_tag)


if __name__ == "__main__":
    main()
