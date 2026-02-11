#!/usr/bin/env python3
"""
Utilities for parsing and formatting RStudio release names from version/RELEASE file.

The version/RELEASE file contains the release name in title case with spaces
(e.g., "Globemaster Allium"). This module converts these names to the lowercase
hyphenated format used for branch names (e.g., "globemaster-allium").
"""
import re
from pathlib import Path
from typing import Optional


def parse_release_name(release_name: str) -> str:
    """
    Convert a release name to lowercase with dashes instead of spaces.

    Takes a two-word release name (typically in title case with spaces) and
    converts it to the branch name format (lowercase with dashes).

    Args:
        release_name: The release name to parse (e.g., "Globemaster Allium")

    Returns:
        The formatted branch name (e.g., "globemaster-allium")

    Raises:
        ValueError: If the input is empty or contains invalid characters

    Examples:
        >>> parse_release_name("Globemaster Allium")
        'globemaster-allium'
        >>> parse_release_name("Cherry Blossom")
        'cherry-blossom'
        >>> parse_release_name("  Ghost   Orchid  ")
        'ghost-orchid'
    """
    if not release_name or not release_name.strip():
        raise ValueError("Release name cannot be empty")

    # Strip leading/trailing whitespace
    cleaned = release_name.strip()

    # Replace multiple spaces with single space
    cleaned = re.sub(r'\s+', ' ', cleaned)

    # Validate the input contains only letters and spaces (before conversion)
    if not re.match(r'^[a-zA-Z]+( [a-zA-Z]+)*$', cleaned):
        raise ValueError(
            f"Invalid release name: '{release_name}'. "
            "Release names must contain only letters and spaces."
        )

    # Convert to lowercase and replace spaces with dashes
    branch_name = cleaned.lower().replace(' ', '-')

    return branch_name


def read_release_file(release_file_path: Optional[Path] = None) -> str:
    """
    Read the release name from the version/RELEASE file.

    Args:
        release_file_path: Path to the RELEASE file. If None, uses the default
                          path relative to the repository root.

    Returns:
        The release name as a string (e.g., "Globemaster Allium")

    Raises:
        FileNotFoundError: If the RELEASE file doesn't exist
        ValueError: If the RELEASE file is empty

    Examples:
        >>> # Assuming version/RELEASE contains "Globemaster Allium"
        >>> read_release_file()  # doctest: +SKIP
        'Globemaster Allium'
    """
    if release_file_path is None:
        # Default path: assume we're in .github/actions/release/ and go up to repo root
        script_dir = Path(__file__).parent
        repo_root = script_dir.parent.parent.parent
        release_file_path = repo_root / "version" / "RELEASE"

    if not release_file_path.exists():
        raise FileNotFoundError(f"RELEASE file not found at: {release_file_path}")

    content = release_file_path.read_text().strip()

    if not content:
        raise ValueError(f"RELEASE file is empty: {release_file_path}")

    # Return only the first line (in case there are multiple lines)
    first_line = content.split('\n')[0].strip()

    if not first_line:
        raise ValueError(f"First line of RELEASE file is empty: {release_file_path}")

    return first_line


def get_next_release_branch(release_file_path: Optional[Path] = None) -> str:
    """
    Get the next release branch name from the version/RELEASE file.

    This is a convenience function that combines reading the RELEASE file
    and formatting it as a branch name.

    Args:
        release_file_path: Path to the RELEASE file. If None, uses the default path.

    Returns:
        The formatted branch name (e.g., "globemaster-allium")

    Raises:
        FileNotFoundError: If the RELEASE file doesn't exist
        ValueError: If the RELEASE file is empty or contains invalid data

    Examples:
        >>> get_next_release_branch()  # doctest: +SKIP
        'globemaster-allium'
    """
    release_name = read_release_file(release_file_path)
    return parse_release_name(release_name)


if __name__ == "__main__":
    # When run as a script, print the next release branch name
    import sys

    try:
        if len(sys.argv) > 1:
            # Allow specifying a custom RELEASE file path
            branch_name = get_next_release_branch(Path(sys.argv[1]))
        else:
            # Use default path
            branch_name = get_next_release_branch()

        print(branch_name)
        sys.exit(0)
    except (FileNotFoundError, ValueError) as e:
        print(f"Error: {e}", file=sys.stderr)
        sys.exit(1)
