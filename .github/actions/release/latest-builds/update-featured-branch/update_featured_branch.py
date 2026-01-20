#!/usr/bin/env python3
"""
Update the featured branch flag in _index.md for the dailies site.
"""
import argparse
import re
import sys
from pathlib import Path

# Add parent directories to path for imports
sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from version_utils import validate_branch_name

# Constants
REPO_PATH = 'latest-builds-repo'


def update_featured_branch(next_release_branch: str) -> None:
    """
    Update the featured flag in the _index.md file for a branch.

    Args:
        next_release_branch: Release branch name (lowercase with hyphens, e.g., "cherry-blossom")

    Raises:
        ValueError: If next_release_branch is invalid
    """
    # Validate input to prevent path traversal
    validated_branch_name = validate_branch_name(next_release_branch)

    index_file = Path(REPO_PATH) / "content" / "rstudio" / validated_branch_name / "_index.md"

    if not index_file.exists():
        raise FileNotFoundError(f"Index file not found: {index_file}")

    # Read the file
    with open(index_file, "r") as f:
        content = f.read()

    # Check if featured flag already exists
    if re.search(r'^featured:\s*true', content, re.MULTILINE):
        print(f"Branch {validated_branch_name} is already featured")
        return

    # Update or add featured flag
    if re.search(r'^featured:\s*false', content, re.MULTILINE):
        # Replace featured: false with featured: true
        content = re.sub(
            r'^featured:\s*false',
            'featured: true',
            content,
            flags=re.MULTILINE
        )
        print(f"Updated featured flag to true for {validated_branch_name}")
    else:
        # Add featured: true after the "type: branch" line to match the standard pattern
        match = re.search(r'^type:\s*branch\s*$', content, re.MULTILINE)
        if match:
            pos = match.end()
            # Add newline + featured: true
            content = content[:pos] + "\nfeatured: true" + content[pos:]
            print(f"Added featured: true flag for {validated_branch_name}")
        else:
            raise ValueError(f"Could not find 'type: branch' line in {index_file}")

    # Write the file back
    with open(index_file, "w") as f:
        f.write(content)

    print(f"Updated featured branch: {index_file}")


def main():
    parser = argparse.ArgumentParser(description="Update featured branch in latest-builds")
    parser.add_argument("--next-release-branch", required=True, help="Release branch name (lowercase with hyphens)")

    args = parser.parse_args()

    update_featured_branch(args.next_release_branch)


if __name__ == "__main__":
    main()
