#!/usr/bin/env python3
"""
Upload RStudio binaries to Cloudsmith private repository.

This script downloads RStudio binaries from S3 and uploads them to Cloudsmith
repositories for various products (OSS Desktop, OSS Server, Desktop Pro, Workbench)
and operating systems.
"""
import argparse
import asyncio
import json
import sys
from enum import Enum
from pathlib import Path
from typing import List, Optional, cast

import httpx
from pydantic import BaseModel, Field, ValidationError

# Import version utilities from parent directory
sys.path.insert(0, str(Path(__file__).parent.parent.parent))
from version_utils import parse_pro_version, parse_os_version

S3_BASE_URL = "https://s3.amazonaws.com/rstudio-ide-build/"
MAX_CONCURRENT = 10 
UPLOAD_TIMEOUT = 600 # 10 minutes in seconds

class Namespace(str, Enum):
    """Cloudsmith namespace options."""
    OPEN = "open"
    PRO = "pro"

class Build(BaseModel):
    """Represents an S3 build and its cloudsmith targets."""
    s3_build: str = Field(..., description="S3 build directory (e.g., 'jammy', 'rhel9')")
    cloudsmith_targets: List[str] = Field(..., description="Cloudsmith distro versions (e.g., ['bookworm', 'trixie'])")


class Distribution(BaseModel):
    """Represents a distribution family."""
    family: str = Field(..., description="Distribution family (e.g., 'debian', 'ubuntu', 'el')")
    arch: str = Field(..., description="Architecture (e.g., 'amd64', 'x86_64')")
    builds: List[Build] = Field(..., description="List of builds for this distribution")
    package_name: str | None = Field(None, description="Override package name for this distribution")

    # Parent product reference (set after model construction)
    _product: Optional['Product'] = None

    def get_package_name(self) -> str:
        """Get the effective package name, using override if present, otherwise the parent product's default."""
        if self._product is None:
            raise RuntimeError("Distribution._product not set. Call _setup_parent_refs() after loading config.")
        return self.package_name or self._product.package_name

    @property
    def file_extension(self) -> str:
        """Get the file extension based on architecture."""
        return "deb" if self.arch == "amd64" else "rpm"


class Product(BaseModel):
    """Represents a product."""
    namespace: Namespace = Field(..., description="Cloudsmith namespace ('open' or 'pro')")
    s3_type: str = Field(..., description="S3 build type ('electron' or 'server')")
    package_name: str = Field(..., description="Default package name")
    distributions: List[Distribution] = Field(..., description="List of distributions")


class BinariesConfig(BaseModel):
    """Root configuration."""
    cloudsmith_org: str = Field(..., description="Cloudsmith organization")
    products: dict[str, Product] = Field(..., description="Products to upload")

    def _setup_parent_refs(self) -> None:
        """Set up parent references for all distributions."""
        for product in self.products.values():
            for distro in product.distributions:
                distro._product = product


class BinaryConfig(BaseModel):
    """Configuration for a single binary upload."""
    s3_path: str
    owner: str
    repo: str
    cloudsmith_repo: str
    package_name: str
    cloudsmith_version: str

    @property
    def owner_repo(self) -> str:
        """Return OWNER/REPO format for list commands (e.g., 'posit/open')."""
        return f"{self.owner}/{self.repo}"

    @property
    def filename(self) -> str:
        """Extract filename from S3 path."""
        return self.s3_path.split('/')[-1]

    @property
    def package_type(self) -> str:
        """Infer package type from filename extension."""
        if self.filename.endswith('.deb'):
            return 'deb'
        elif self.filename.endswith('.rpm'):
            return 'rpm'
        else:
            raise ValueError(f"Unable to infer package type from {self.filename}")


def load_binaries_config(config_path: Path) -> BinariesConfig:
    with open(config_path) as f:
        data = json.load(f)

    config = BinariesConfig.model_validate(data)
    config._setup_parent_refs()
    return config


def get_binary_configs(
    os_version,  # OsVersion object
    pro_version,  # ProVersion object
    current_release_branch: str = "globemaster-allium",
    config_path: Path | None = None
) -> List[BinaryConfig]:
    if config_path is None:
        config_path = Path(__file__).parent / "binaries" / f"{current_release_branch}.json"

    config = load_binaries_config(config_path)

    cloudsmith_org = config.cloudsmith_org
    configs = []

    for _, product in config.products.items():
        version_obj = os_version if product.namespace == Namespace.OPEN else pro_version
        file_version = version_obj.file_version
        cloudsmith_version = version_obj.full_version

        for distro in product.distributions:
            package_name = distro.get_package_name()

            for build in distro.builds:
                for cloudsmith_target in build.cloudsmith_targets:
                    # Construct S3 path using file_version (with dashes)
                    s3_path = (
                        f"{product.s3_type}/{build.s3_build}/{distro.arch}/"
                        f"{package_name}-{file_version}-{distro.arch}.{distro.file_extension}"
                    )

                    cloudsmith_repo = (
                        f"{cloudsmith_org}/{product.namespace.value}/"
                        f"{distro.family}/{cloudsmith_target}"
                    )

                    configs.append(BinaryConfig(
                        s3_path=s3_path,
                        owner=cloudsmith_org,
                        repo=product.namespace.value,
                        cloudsmith_repo=cloudsmith_repo,
                        package_name=package_name,
                        cloudsmith_version=cloudsmith_version
                    ))

    return configs


# ============================================================================
# CLI Runner
# ============================================================================

async def run_cli_command(
    cmd: List[str],
    description: str,
    raise_on_error: bool = True
) -> tuple[int, str, str]:
    """
    Run a CLI command and return (returncode, stdout, stderr).

    Args:
        cmd: Command and arguments as a list
        description: Human-readable description for error messages
        raise_on_error: If True, raise RuntimeError on non-zero return code

    Returns:
        Tuple of (returncode, stdout, stderr) as strings

    Raises:
        RuntimeError: If raise_on_error=True and command returns non-zero
    """
    try:
        process = await asyncio.create_subprocess_exec(
            *cmd,
            stdout=asyncio.subprocess.PIPE,
            stderr=asyncio.subprocess.PIPE
        )

        stdout, stderr = await process.communicate()
        returncode = process.returncode if process.returncode is not None else -1
        stdout_text = stdout.decode().strip()
        stderr_text = stderr.decode().strip()

        if returncode != 0:
            error_parts = [description]
            error_parts.append(f"Command: {' '.join(cmd)}")
            error_parts.append(f"Return code: {returncode}")

            if stderr_text:
                error_parts.append(f"stderr: {stderr_text}")
            if stdout_text:
                error_parts.append(f"stdout: {stdout_text}")

            error_msg = "\n  ".join(error_parts)
            print(f"ERROR: {error_msg}")

            if raise_on_error:
                raise RuntimeError(error_msg)

        return returncode, stdout_text, stderr_text

    except RuntimeError:
        raise
    except Exception as e:
        error_msg = f"{description}: {e}"
        print(f"ERROR: {error_msg}")
        raise RuntimeError(error_msg)


# ============================================================================
# Pre-check Functions
# ============================================================================

async def check_cloudsmith_package_exists(config: BinaryConfig) -> tuple[bool, str]:
    """
    Check if a package already exists in Cloudsmith repository.

    Returns (exists, filename) where exists is True if package is found.
    Raises RuntimeError if the check fails.
    """
    cmd = [
        "cloudsmith", "list", "packages",
        config.owner_repo,
        "--query", f"name:{config.package_name} AND version:{config.cloudsmith_version}",
        "--output-format", "json"
    ]

    _, stdout_text, _ = await run_cli_command(
        cmd,
        description=f"Failed to check Cloudsmith for {config.filename}",
        raise_on_error=True
    )

    try:
        packages = json.loads(stdout_text)
        exists = len(packages) > 0
        return exists, config.filename
    except json.JSONDecodeError as e:
        error_msg = f"Could not parse Cloudsmith response for {config.filename}: {e}"
        print(f"ERROR: {error_msg}")
        raise RuntimeError(error_msg)


async def verify_cloudsmith_packages(configs: List[BinaryConfig]) -> tuple[List[BinaryConfig], List[str]]:
    """
    Check which packages already exist in Cloudsmith.

    Returns (packages_to_upload, existing_packages).
    Raises RuntimeError if any check fails.
    """
    print(f"Checking Cloudsmith for existing packages ({len(configs)} total)...")

    packages_to_upload = []
    existing_packages = []

    tasks = [
        check_cloudsmith_package_exists(config)
        for config in configs
    ]

    results = await asyncio.gather(*tasks, return_exceptions=True)

    # Check for any errors in the results - if there are any halt the process
    errors = [r for r in results if isinstance(r, Exception)]
    if errors:
        raise errors[0]

    # Filter to only successful results (all exceptions were already raised above)
    successful_results = cast(
        List[tuple[bool, str]],
        [r for r in results if not isinstance(r, Exception)]
    )

    for config, (exists, filename) in zip(configs, successful_results):
        if exists:
            existing_packages.append(filename)
        else:
            packages_to_upload.append(config)

    if existing_packages:
        print(f"\nFound {len(existing_packages)} package(s) already in Cloudsmith (will skip):")
        for pkg in existing_packages:
            print(f"  ✓ {pkg}")
        print()

    if packages_to_upload:
        print(f"{len(packages_to_upload)} package(s) need to be uploaded.\n")
    else:
        print("All packages already exist in Cloudsmith. Nothing to upload.\n")

    return packages_to_upload, existing_packages


async def check_s3_object_exists(session: httpx.AsyncClient, s3_base_url: str, config: BinaryConfig) -> tuple[bool, str]:
    """Check if an S3 object exists using HEAD request."""
    url = f"{s3_base_url}{config.s3_path}"

    try:
        response = await session.head(url, follow_redirects=True)
        if response.status_code == 200:
            return True, url
        elif response.status_code == 404:
            return False, url
        else:
            print(f"WARNING: Unexpected status {response.status_code} for {url}")
            return False, url
    except httpx.HTTPError as e:
        print(f"ERROR: Failed to check {url}: {e}")
        return False, url


async def verify_all_s3_objects(configs: List[BinaryConfig], s3_base_url: str) -> tuple[List[BinaryConfig], List[str]]:
    """Verify all S3 objects exist before starting downloads. Returns (valid_configs, missing_urls)."""
    print(f"Pre-checking {len(configs)} S3 objects...")

    valid_configs = []
    missing_urls = []

    async with httpx.AsyncClient(timeout=httpx.Timeout(30.0)) as session:
        tasks = [
            check_s3_object_exists(session, s3_base_url, config)
            for config in configs
        ]

        results = await asyncio.gather(*tasks)

        for config, (exists, url) in zip(configs, results):
            if exists:
                valid_configs.append(config)
            else:
                missing_urls.append(url)

    if missing_urls:
        print(f"\nERROR: {len(missing_urls)} S3 object(s) not found:")
        for url in missing_urls:
            print(f"  - {url}")
        print()
    else:
        print(f"All {len(configs)} S3 objects verified successfully.\n")

    return valid_configs, missing_urls


# ============================================================================
# Download and Upload Functions
# ============================================================================

async def download_binary_async(session: httpx.AsyncClient, s3_base_url: str, config: BinaryConfig) -> bool:
    """Download binary from S3 using async HTTP."""
    url = f"{s3_base_url}{config.s3_path}"
    print(f"Downloading: {url}")

    try:
        async with session.stream("GET", url) as response:
            response.raise_for_status()

            with open(config.filename, "wb") as f:
                async for chunk in response.aiter_bytes(chunk_size=8192):
                    f.write(chunk)

        if not Path(config.filename).exists():
            print(f"ERROR: Download failed, file not found: {config.filename}")
            return False

        print(f"Downloaded: {config.filename}")
        return True

    except httpx.HTTPError as e:
        print(f"ERROR: Failed to download {url}: {e}")
        return False


async def upload_to_cloudsmith_async(config: BinaryConfig, dry_run: bool) -> bool:
    """Upload binary to Cloudsmith using async subprocess."""
    cmd = ["cloudsmith", "push", config.package_type, "--verbose"]

    if dry_run:
        cmd.append("--dry-run")
        print(f"DRY-RUN: Uploading {config.filename} to {config.cloudsmith_repo}")
    else:
        print(f"Uploading {config.filename} to {config.cloudsmith_repo}")

    cmd.extend([config.cloudsmith_repo, config.filename])

    print(f"Running command: {' '.join(cmd)}")

    try:
        returncode, stdout_text, _ = await run_cli_command(
            cmd,
            description=f"Failed to upload {config.filename}",
            raise_on_error=False
        )

        if returncode != 0:
            return False

        if stdout_text:
            print(stdout_text)

        return True

    except Exception as e:
        print(f"ERROR: Unexpected error uploading {config.filename}: {e}")
        return False


async def process_binary_async(
    session: httpx.AsyncClient,
    config: BinaryConfig,
    s3_base_url: str,
    dry_run: bool,
    semaphore: asyncio.Semaphore
) -> tuple[bool, BinaryConfig]:
    """Process a single binary (download + upload) with concurrency control."""
    async with semaphore:
        if not await download_binary_async(session, s3_base_url, config):
            return False, config

        if not await upload_to_cloudsmith_async(config, dry_run):
            return False, config

        return True, config


async def process_all_binaries(configs: List[BinaryConfig], s3_base_url: str, dry_run: bool) -> tuple[int, int]:
    """Process all binaries concurrently."""
    semaphore = asyncio.Semaphore(MAX_CONCURRENT)
    success_count = 0
    failure_count = 0

    async with httpx.AsyncClient(timeout=httpx.Timeout(UPLOAD_TIMEOUT)) as session:
        tasks = [
            process_binary_async(session, config, s3_base_url, dry_run, semaphore)
            for config in configs
        ]

        for i, coro in enumerate(asyncio.as_completed(tasks), 1):
            success, config = await coro

            if success:
                print(f"SUCCESS ({i}/{len(configs)}): {config.filename} -> {config.cloudsmith_repo}")
                success_count += 1
            else:
                print(f"FAILED ({i}/{len(configs)}): {config.filename}")
                failure_count += 1

    return success_count, failure_count


# ============================================================================
# Main
# ============================================================================

def main():
    parser = argparse.ArgumentParser(
        description="Upload RStudio binaries to Cloudsmith private repository"
    )
    parser.add_argument(
        "--os-version",
        required=True,
        help="RStudio OS version (e.g., 2026.01.0+392)"
    )
    parser.add_argument(
        "--pro-version",
        required=True,
        help="RStudio Pro version (e.g., 2026.01.0+392.pro5)"
    )
    parser.add_argument(
        "--current-release-branch",
        default="globemaster-allium",
        help="Current release branch (e.g., globemaster-allium)"
    )
    parser.add_argument(
        "--dry-run",
        action="store_true",
        help="Download binaries and check repo validity but don't upload"
    )

    args = parser.parse_args()

    # Parse and normalize versions using version_utils
    try:
        pro_parsed = parse_pro_version(args.pro_version)
    except ValueError as e:
        print(f"ERROR: Invalid pro version format: {e}")
        return 1
    
    try:
        os_parsed = parse_os_version(args.os_version)
    except ValueError as e:
        print(f"ERROR: Invalid OS version format: {e}")
        return 1

    print(f"OS Version: {os_parsed}")
    print(f"Pro Version: {pro_parsed}")
    print(f"Current release branch: {args.current_release_branch}")
    print(f"Dry run: {args.dry_run}")
    print()

    try:
        configs = get_binary_configs(os_parsed, pro_parsed, args.current_release_branch)
    except ValidationError as e:
        print(f"ERROR: Invalid configuration file:")
        print(e)
        return 1
    except FileNotFoundError as e:
        print(f"ERROR: Configuration file not found: {e}")
        return 1
    except json.JSONDecodeError as e:
        print(f"ERROR: Malformed JSON in configuration file: {e}")
        return 1

    print(f"Processing {len(configs)} binaries with {MAX_CONCURRENT} concurrent workers")

    # Pre-check all S3 objects exist
    valid_configs, missing_urls = asyncio.run(
        verify_all_s3_objects(configs, S3_BASE_URL)
    )

    if missing_urls:
        print(f"ERROR: Cannot proceed with upload. {len(missing_urls)} S3 object(s) are missing.")
        return 1

    # Check which packages already exist in Cloudsmith
    try:
        configs_to_upload, existing_packages = asyncio.run(
            verify_cloudsmith_packages(valid_configs)
        )
    except RuntimeError as e:
        print(f"ERROR: Cannot proceed with upload. Cloudsmith package verification failed.")
        return 1

    if not configs_to_upload:
        print("All packages already exist in Cloudsmith. Nothing to do.")
        return 0

    # Process all binaries that need to be uploaded
    success_count, failure_count = asyncio.run(
        process_all_binaries(configs_to_upload, S3_BASE_URL, args.dry_run)
    )

    print(f"\n{'='*70}")
    print(f"Summary: {success_count} succeeded, {failure_count} failed, {len(existing_packages)} skipped (already in Cloudsmith)")
    print(f"{'='*70}")

    return 0 if failure_count == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
