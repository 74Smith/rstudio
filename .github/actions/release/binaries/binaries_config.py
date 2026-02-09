#!/usr/bin/env python3
"""
Shared configuration models for RStudio release binaries.

These models define the structure of the JSON configuration files that specify
which binary files should be deployed for each release branch.
"""

import json
from enum import Enum
from pathlib import Path
from typing import ClassVar, Dict, FrozenSet, List, Optional
from pydantic import BaseModel


# Constants - these values are the same across all release branches
DEFAULT_S3_SOURCE_BUCKET = "rstudio-ide-build"
DEFAULT_S3_SERVER_RELEASE_BUCKET = "rstudio-server"
DEFAULT_S3_DESKTOP_RELEASE_BUCKET = "rstudio-desktop"
DEFAULT_S3_DEBUG_SOURCE_BUCKET = "rstudio-debug-symbols"
DEFAULT_S3_DEBUG_DEST_BUCKET = "rstudio-dbginfo"
DEFAULT_CLOUDSMITH_ORG = "posit"


class ProductLicense(str, Enum):
    """Product license: OSS or Pro."""
    OSS = "oss"
    PRO = "pro"


class ProductFamily(str, Enum):
    """Product family for download categorization."""
    DESKTOP = "desktop"
    SERVER = "server"
    SESSION = "session"


class ProductType(str, Enum):
    """Product type - the actual product being built."""
    ELECTRON = "electron"
    SERVER = "server"
    SELINUX = "selinux"
    SESSION = "session"

    @property
    def family(self) -> ProductFamily:
        """Derive the product family from the product type.

        Returns:
            ProductFamily enum value
        """
        if self == ProductType.ELECTRON:
            return ProductFamily.DESKTOP
        elif self == ProductType.SESSION:
            return ProductFamily.SESSION
        elif self in (ProductType.SERVER, ProductType.SELINUX):
            return ProductFamily.SERVER
        else:
            raise ValueError(f"Unknown product type for family derivation: {self}")


class Format(str, Enum):
    """File format enum for download categorization."""
    INSTALLER = "installer"
    ARCHIVE = "archive"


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


class PlatformMetadata(BaseModel):
    """Metadata for a platform in rstudio.com downloads system."""
    display_name: str  # "Red Hat 10"
    architecture: str  # "64bit", "32bit", "universal"
    icon: str  # "os_linux.png", "os_win.png", "os_mac.png"
    category: str  # "desktop" or "server"


class RStudioComConfig(BaseModel):
    """Configuration for rstudio.com downloads page."""
    targets: List[str]  # rstudio-com platform names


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

    # Product type to destination bucket mapping
    DESKTOP_PRODUCTS: ClassVar[FrozenSet[ProductType]] = frozenset([ProductType.ELECTRON, ProductType.SESSION])
    SERVER_PRODUCTS: ClassVar[FrozenSet[ProductType]] = frozenset([ProductType.SERVER, ProductType.SELINUX])

    # Platform to Cloudsmith family mapping
    PLATFORM_TO_FAMILY: ClassVar[Dict[str, str]] = {
        "jammy": "ubuntu",
        "noble": "ubuntu",
        "focal": "ubuntu",
        "rhel8": "el",
        "rhel9": "el",
        "opensuse15": "opensuse",
    }

    product_type: ProductType
    platform: str
    arch: Optional[str]
    package_name: str
    filename_template: str
    destination_path_prefix: Optional[str] = None
    cloudsmith: Optional[CloudsmithConfig] = None
    rstudio_com: Optional[RStudioComConfig] = None

    @property
    def version_type(self) -> ProductLicense:
        return ProductLicense.OSS if self.package_name in self.OSS_PACKAGES else ProductLicense.PRO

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
        """Derive destination bucket from product_type.

        All files are deployed to stable release buckets.
        """
        if self.product_type in self.DESKTOP_PRODUCTS:
            return "rstudio-desktop"
        elif self.product_type in self.SERVER_PRODUCTS:
            return "rstudio-server"
        else:
            raise ValueError(f"Unknown product_type for bucket derivation: {self.product_type}")

    @property
    def cloudsmith_namespace(self) -> Optional[str]:
        if not self.cloudsmith:
            return None

        return "open" if self.version_type == ProductLicense.OSS else "pro"

    def get_filename(self, version: str) -> str:
        return self.filename_template.replace("{version}", version)

    def get_s3_source_path(self, version: str) -> str:
        filename = self.get_filename(version)
        if self.arch:
            return f"{self.product_type.value}/{self.platform}/{self.arch}/{filename}"
        else:
            return f"{self.product_type.value}/{self.platform}/{filename}"

    def get_stable_release_dest_path(self, version: str) -> str:
        """Get the destination S3 path for stable release deployment.

        Uses destination_path_prefix if specified (for SELinux files),
        otherwise uses s3_type as the prefix.
        """
        filename = self.get_filename(version)

        # Use custom prefix if specified (for SELinux files)
        prefix = self.destination_path_prefix if self.destination_path_prefix else self.product_type.value

        if self.arch:
            return f"{prefix}/{self.platform}/{self.arch}/{filename}"
        else:
            return f"{prefix}/{self.platform}/{filename}"

    @property
    def is_oss(self) -> bool:
        """Check if this is an OSS version file."""
        return self.version_type == ProductLicense.OSS

    @property
    def is_pro(self) -> bool:
        """Check if this is a Pro version file."""
        return self.version_type == ProductLicense.PRO


    @property
    def format(self) -> Format:
        """Derive format from file_type.

        Returns:
            Format enum value
        """
        file_type = self.file_type
        if file_type in ("deb", "rpm", "dmg", "exe", "tar.gz"):
            return Format.INSTALLER
        elif file_type == "zip":
            return Format.ARCHIVE
        else:
            raise ValueError(f"Unknown file_type for format derivation: {file_type}")

    @property
    def download_category(self) -> str:
        """Derive the download category from file properties.

        The category name follows the pattern: {product}_{family}_{format}
        For SELinux packages, "selinux" replaces product_family in the name.

        Returns:
            Category string (e.g., "oss_desktop_installer", "pro_selinux_installer")
        """
        parts = [self.version_type.value]

        # For selinux, use "selinux" instead of product_family in the name
        if self.product_type == ProductType.SELINUX:
            parts.append("selinux")
        else:
            parts.append(self.product_type.family.value)

        parts.append(self.format.value)

        return "_".join(parts)


class BinariesConfig(BaseModel):
    s3_source_bucket: str = DEFAULT_S3_SOURCE_BUCKET
    s3_server_release_bucket: str = DEFAULT_S3_SERVER_RELEASE_BUCKET
    s3_desktop_release_bucket: str = DEFAULT_S3_DESKTOP_RELEASE_BUCKET
    s3_debug_source_bucket: str = DEFAULT_S3_DEBUG_SOURCE_BUCKET
    s3_debug_dest_bucket: str = DEFAULT_S3_DEBUG_DEST_BUCKET
    cloudsmith_org: str = DEFAULT_CLOUDSMITH_ORG
    platform_metadata: Dict[str, PlatformMetadata] = {}
    files: List[FileConfig]


def get_config_path(branch_name: str) -> Path:
    return Path(__file__).parent / "data" / f"{branch_name}.json"


def get_platform_metadata_path() -> Path:
    return Path(__file__).parent / "data" / "platform_metadata.json"


def load_platform_metadata() -> Dict[str, PlatformMetadata]:
    """Load shared platform metadata from platform_metadata.json."""
    metadata_path = get_platform_metadata_path()
    if not metadata_path.exists():
        return {}

    with open(metadata_path) as f:
        data = json.load(f)

    return {name: PlatformMetadata(**meta) for name, meta in data.items()}


def load_binaries_config(config_path: Path) -> BinariesConfig:
    if not config_path.exists():
        raise FileNotFoundError(f"Configuration file not found: {config_path}")

    with open(config_path) as f:
        data = json.load(f)

    # Load shared platform metadata and merge it
    # Config-specific metadata takes precedence over shared metadata
    shared_metadata = load_platform_metadata()
    config_metadata = data.get("platform_metadata", {})
    merged_metadata = {**shared_metadata, **config_metadata}
    data["platform_metadata"] = merged_metadata

    return BinariesConfig(**data)


def load_binaries_config_for_branch(branch_name: str) -> BinariesConfig:
    config_path = get_config_path(branch_name)
    return load_binaries_config(config_path)
