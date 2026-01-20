#!/usr/bin/env python3
import re
from dataclasses import dataclass


@dataclass
class ProVersion:
    """
    Parsed components of a RStudio Pro version.

    Example: "2026.01.0+392.pro5"
    - short_version: "2026.01.0"
    - build_info: "392.pro5"
    - full_version: "2026.01.0+392.pro5"
    - file_version: "2026.01.0-392.pro5" (with dash instead of plus)
    - year: 2026
    - month: 1
    """
    short_version: str    # "2026.01.0"
    build_info: str       # "392.pro5"
    full_version: str     # "2026.01.0+392.pro5"
    file_version: str     # "2026.01.0-392.pro5"
    year: int             # 2026
    month: int            # 1


@dataclass
class OsVersion:
    """
    Parsed components of an OS version.

    Example: "2026.01.0+392" or "2026.01"
    - year: 2026
    - month: 1
    - year_month: "2026.01"
    """
    year: int             # 2026
    month: int            # 1
    year_month: str       # "2026.01"


def parse_pro_version(version: str) -> ProVersion:
    """
    Parse a full RStudio Pro version string.

    Args:
        version: Full pro version like "2026.01.0+392.pro5"

    Returns:
        ProVersion with all components

    Raises:
        ValueError: If version format is invalid

    Examples:
        >>> v = parse_pro_version("2026.01.0+392.pro5")
        >>> v.short_version
        '2026.01.0'
        >>> v.year
        2026
    """
    # Validate format: YYYY.MM.P+BBB.proN
    pattern = r'^(\d{4})\.(\d{2})\.(\d+)\+(\d+\.pro\d+)$'
    match = re.match(pattern, version)

    if not match:
        raise ValueError(
            f"Invalid version format: {version}. "
            "Expected format like YYYY.MM.P+BBB.proN (e.g., 2026.01.0+392.pro5)"
        )

    year = int(match.group(1))
    month = int(match.group(2))
    patch = match.group(3)
    build_info = match.group(4)

    # Validate month
    if month < 1 or month > 12:
        raise ValueError(f"Invalid month in version: {version}")

    short_version = f"{year}.{month:02d}.{patch}"
    file_version = f"{short_version}-{build_info}"

    return ProVersion(
        short_version=short_version,
        build_info=build_info,
        full_version=version,
        file_version=file_version,
        year=year,
        month=month
    )


def parse_os_version(version: str) -> OsVersion:
    """
    Parse an OS version string to extract year and month.

    Args:
        version: Version string like "2026.01.0-392" or "2026.01"

    Returns:
        OsVersion with year, month, and year_month fields

    Raises:
        ValueError: If version format is invalid

    Examples:
        >>> v = parse_os_version("2026.01.0-392")
        >>> v.year
        2026
        >>> v.month
        1
        >>> v.year_month
        '2026.01'
    """
    # Extract YYYY.MM from various formats
    match = re.match(r'^(\d{4})\.(\d{2})', version)
    if not match:
        raise ValueError(
            f"Invalid version format: {version}. "
            "Expected format like YYYY.MM or YYYY.MM.0-123"
        )

    year = int(match.group(1))
    month = int(match.group(2))

    # Validate month
    if month < 1 or month > 12:
        raise ValueError(f"Invalid month in version: {version}")

    return OsVersion(
        year=year,
        month=month,
        year_month=f"{year}.{month:02d}"
    )


def validate_branch_name(branch_name: str) -> str:
    """
    Validate and sanitize a release branch name for use in file paths.

    Branch names must be lowercase alphanumeric characters with hyphens.
    This prevents path traversal attacks.

    Args:
        branch_name: The branch name to validate (e.g., "cherry-blossom")

    Returns:
        The validated branch name (same as input if valid)

    Raises:
        ValueError: If the branch name contains invalid characters

    Examples:
        >>> validate_branch_name("cherry-blossom")
        'cherry-blossom'
        >>> validate_branch_name("ghost-orchid")
        'ghost-orchid'
        >>> validate_branch_name("../etc/passwd")  # doctest: +IGNORE_EXCEPTION_DETAIL
        Traceback (most recent call last):
        ValueError: Invalid branch name
    """
    # Only allow lowercase letters and hyphens
    # Pattern ensures: starts with letter, ends with letter, hyphens only between letter groups
    # Minimum 2 characters (handled by requiring at least one letter on each side of optional hyphens)
    pattern = r'^[a-z]+(-[a-z]+)*$'

    if not re.match(pattern, branch_name):
        raise ValueError(
            f"Invalid branch name: {branch_name}. "
            "Branch names must contain only lowercase letters and hyphens "
            "(e.g., 'cherry-blossom', 'ghost-orchid')"
        )

    # Additional check: prevent single character names
    if len(branch_name) < 2:
        raise ValueError(f"Branch name too short: {branch_name}")

    return branch_name
