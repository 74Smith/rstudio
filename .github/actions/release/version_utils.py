#!/usr/bin/env python3
import re
from dataclasses import dataclass


@dataclass
class ProVersion:
    """
    Parsed components of a RStudio Pro version.

    Example: "2026.01.0+392.pro5"
    - short_version: "2026.01.0"
    - build_number: 392
    - pro_number: 5
    - build_info: "392.pro5"
    - full_version: "2026.01.0+392.pro5"
    - file_version: "2026.01.0-392.pro5" (with dash instead of plus)
    - year: 2026
    - month: 1
    - patch: 0
    """
    short_version: str    # "2026.01.0"
    build_number: int     # 392
    pro_number: int       # 5
    full_version: str     # "2026.01.0+392.pro5"
    file_version: str     # "2026.01.0-392.pro5"
    year: int             # 2026
    month: int            # 1
    patch: int            # 0
    build_info: str       # "392.pro5"


@dataclass
class OsVersion:
    """
    Parsed components of an OS version.

    Example: "2026.01.0+392"
    - short_version: "2026.01.0"
    - build_number: 392
    - full_version: "2026.01.0+392"
    - file_version: "2026.01.0-392" (with dash instead of plus)
    - year: 2026
    - month: 1
    - patch: 0
    - year_month: "2026.01" (for backward compatibility)
    """
    short_version: str    # "2026.01.0"
    build_number: int     # 392
    full_version: str     # "2026.01.0+392"
    file_version: str     # "2026.01.0-392"
    year: int             # 2026
    month: int            # 1
    patch: int            # 0

    @property
    def year_month(self) -> str:
        """Year and month in YYYY.MM format"""
        return f"{self.year}.{self.month:02d}"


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
        >>> v.build_number
        392
        >>> v.pro_number
        5
    """
    # Validate format: YYYY.MM.P+BBB.proN
    pattern = r'^(\d{4})\.(\d{2})\.(\d+)\+(\d+)\.pro(\d+)$'
    match = re.match(pattern, version)

    if not match:
        raise ValueError(
            f"Invalid version format: {version}. "
            "Expected format like YYYY.MM.P+BBB.proN (e.g., 2026.01.0+392.pro5)"
        )

    year = int(match.group(1))
    month = int(match.group(2))
    patch = int(match.group(3))
    build_number = int(match.group(4))
    pro_number = int(match.group(5))

    # Validate month
    if month < 1 or month > 12:
        raise ValueError(f"Invalid month in version: {version}")

    short_version = f"{year}.{month:02d}.{patch}"
    build_info = f"{build_number}.pro{pro_number}"
    file_version = f"{short_version}-{build_info}"

    return ProVersion(
        short_version=short_version,
        build_number=build_number,
        pro_number=pro_number,
        build_info=build_info,
        full_version=version,
        file_version=file_version,
        year=year,
        month=month,
        patch=patch
    )


def parse_os_version(version: str) -> OsVersion:
    """
    Parse an OS version string.

    Args:
        version: Version string like "2026.01.0+392", "2026.01.0-392", or "2026.01"

    Returns:
        OsVersion with all version components

    Raises:
        ValueError: If version format is invalid

    Examples:
        >>> v = parse_os_version("2026.01.0+392")
        >>> v.year
        2026
        >>> v.month
        1
        >>> v.short_version
        '2026.01.0'
        >>> v.build_number
        392
    """
    # Try full format with + or -: YYYY.MM.P+BBB or YYYY.MM.P-BBB
    full_pattern = r'^(\d{4})\.(\d{2})\.(\d+)[+\-](\d+)(?:\.pro\d+)?$'
    match = re.match(full_pattern, version)

    if match:
        year = int(match.group(1))
        month = int(match.group(2))
        patch = int(match.group(3))
        build_number = int(match.group(4))

        # Validate month
        if month < 1 or month > 12:
            raise ValueError(f"Invalid month in version: {version}")

        short_version = f"{year}.{month:02d}.{patch}"
        full_version = f"{short_version}+{build_number}"
        file_version = f"{short_version}-{build_number}"

        return OsVersion(
            short_version=short_version,
            build_number=build_number,
            full_version=full_version,
            file_version=file_version,
            year=year,
            month=month,
            patch=patch
        )

    # Try short format: YYYY.MM or YYYY.MM.P
    short_pattern = r'^(\d{4})\.(\d{2})(?:\.(\d+))?$'
    match = re.match(short_pattern, version)

    if match:
        year = int(match.group(1))
        month = int(match.group(2))
        patch = int(match.group(3)) if match.group(3) else 0

        # Validate month
        if month < 1 or month > 12:
            raise ValueError(f"Invalid month in version: {version}")

        short_version = f"{year}.{month:02d}.{patch}"
        full_version = f"{short_version}+0"
        file_version = f"{short_version}-0"

        return OsVersion(
            short_version=short_version,
            build_number=0,
            full_version=full_version,
            file_version=file_version,
            year=year,
            month=month,
            patch=patch
        )

    raise ValueError(
        f"Invalid version format: {version}. "
        "Expected format like YYYY.MM, YYYY.MM.P, or YYYY.MM.P+BBB"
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
