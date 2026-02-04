#!/usr/bin/env python3
"""
Shared configuration models for RStudio release binaries.

These models define the structure of the JSON configuration files that specify
which binary files should be deployed for each release branch.
"""

import json
from pathlib import Path
from typing import ClassVar, Dict, FrozenSet, List, Optional
from pydantic import BaseModel


class CloudsmithTarget(BaseModel):
    """A Cloudsmith distribution target."""
    family: str  # e.g., "ubuntu", "debian", "el", "fedora"
    version: str  # e.g., "jammy", "bookworm", "9", "42"

    @classmethod
    def parse_target(cls, target: str) -> "CloudsmithTarget":
        """Parse 'family/version' string into CloudsmithTarget.

        Args:
            target: Target string in 'family/version' format (e.g., "ubuntu/jammy")

        Returns:
            CloudsmithTarget object

        Raises:
            ValueError: If target is not in 'family/version' format
        """
        if "/" not in target:
            raise ValueError(f"Target must be in 'family/version' format, got: {target}")
        family, version = target.split("/", 1)
        return cls(family=family, version=version)


class CloudsmithConfig(BaseModel):
    """Configuration for Cloudsmith package repository upload.

    The presence of this config indicates the file should be uploaded to Cloudsmith.
    Targets must be specified in 'family/version' format (e.g., "ubuntu/jammy").
    """
    targets: List[str]  # Expected format: "family/version" (e.g., "ubuntu/jammy")

    def get_parsed_targets(self) -> List[CloudsmithTarget]:
        """Parse all target strings into CloudsmithTarget objects.

        Returns:
            List of CloudsmithTarget objects
        """
        return [CloudsmithTarget.parse_target(t) for t in self.targets]


class FileConfig(BaseModel):
    """Configuration for a single binary file in a release.

    All files are deployed to stable release buckets.
    If cloudsmith is present, the file will also be uploaded to Cloudsmith.
    """
    # OSS package names - all others are PRO
    OSS_PACKAGES: ClassVar[FrozenSet[str]] = frozenset([
        "rstudio",
        "rstudio-server",
        "rstudio-server-rhel"
    ])

    # S3 type to destination bucket mapping
    DESKTOP_S3_TYPES: ClassVar[FrozenSet[str]] = frozenset(["electron", "session"])
    SERVER_S3_TYPES: ClassVar[FrozenSet[str]] = frozenset(["server", "selinux"])

    # Platform to Cloudsmith family mapping
    PLATFORM_TO_FAMILY: ClassVar[Dict[str, str]] = {
        "jammy": "ubuntu",
        "noble": "ubuntu",
        "focal": "ubuntu",
        "rhel8": "el",
        "rhel9": "el",
        "opensuse15": "opensuse",
    }

    s3_type: str
    platform: str
    arch: Optional[str]
    package_name: str
    filename_template: str
    destination_path_prefix: Optional[str] = None
    cloudsmith: Optional[CloudsmithConfig] = None

    @property
    def version_type(self) -> str:
        return "oss" if self.package_name in self.OSS_PACKAGES else "pro"

    @property
    def file_type(self) -> str:
        template = self.filename_template.lower()

        if template.endswith(".tar.gz"):
            return "tar.gz"
        elif template.endswith(".deb"):
            return "deb"
        elif template.endswith(".rpm"):
            return "rpm"
        elif template.endswith(".dmg"):
            return "dmg"
        elif template.endswith(".exe"):
            return "exe"
        elif template.endswith(".zip"):
            return "zip"
        else:
            raise ValueError(f"Cannot derive file_type from filename_template: {self.filename_template}")

    @property
    def destination_bucket(self) -> str:
        """Derive destination bucket from s3_type.

        All files are deployed to stable release buckets.
        """
        if self.s3_type in self.DESKTOP_S3_TYPES:
            return "rstudio-desktop"
        elif self.s3_type in self.SERVER_S3_TYPES:
            return "rstudio-server"
        else:
            raise ValueError(f"Unknown s3_type for bucket derivation: {self.s3_type}")

    @property
    def cloudsmith_namespace(self) -> Optional[str]:
        if not self.cloudsmith:
            return None

        return "open" if self.version_type == "oss" else "pro"

    def get_filename(self, version: str) -> str:
        return self.filename_template.replace("{version}", version)

    def get_s3_source_path(self, version: str) -> str:
        filename = self.get_filename(version)
        if self.arch:
            return f"{self.s3_type}/{self.platform}/{self.arch}/{filename}"
        else:
            return f"{self.s3_type}/{self.platform}/{filename}"

    def get_stable_release_dest_path(self, version: str) -> str:
        """Get the destination S3 path for stable release deployment.

        Uses destination_path_prefix if specified (for SELinux files),
        otherwise uses s3_type as the prefix.
        """
        filename = self.get_filename(version)

        # Use custom prefix if specified (for SELinux files)
        prefix = self.destination_path_prefix if self.destination_path_prefix else self.s3_type

        if self.arch:
            return f"{prefix}/{self.platform}/{self.arch}/{filename}"
        else:
            return f"{prefix}/{self.platform}/{filename}"

    @property
    def is_oss(self) -> bool:
        """Check if this is an OSS version file."""
        return self.version_type == "oss"

    @property
    def is_pro(self) -> bool:
        """Check if this is a Pro version file."""
        return self.version_type == "pro"


class BinariesConfig(BaseModel):
    s3_source_bucket: str
    s3_server_release_bucket: str
    s3_desktop_release_bucket: str
    s3_debug_source_bucket: str
    s3_debug_dest_bucket: str
    cloudsmith_org: Optional[str] = None
    files: List[FileConfig]


def get_config_path(branch_name: str) -> Path:
    return Path(__file__).parent / "data" / f"{branch_name}.json"


def load_binaries_config(config_path: Path) -> BinariesConfig:
    if not config_path.exists():
        raise FileNotFoundError(f"Configuration file not found: {config_path}")

    with open(config_path) as f:
        data = json.load(f)

    return BinariesConfig(**data)


def load_binaries_config_for_branch(branch_name: str) -> BinariesConfig:
    config_path = get_config_path(branch_name)
    return load_binaries_config(config_path)
