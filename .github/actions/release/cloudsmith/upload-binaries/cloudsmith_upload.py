#!/usr/bin/env python3
"""
Upload RStudio binaries to Cloudsmith repository.

This script downloads RStudio binaries from S3 and uploads them to Cloudsmith
repositories for various products (OSS Desktop, OSS Server, Desktop Pro, Workbench)
and operating systems.
"""
import argparse
import asyncio
import json
import sys
from dataclasses import dataclass
from pathlib import Path
from typing import List, cast

import httpx
from pydantic import ValidationError

# Import version utilities and shared config models
sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from version_utils import parse_pro_version, parse_os_version
from binaries.binaries_config import FileConfig, CloudsmithTarget, load_binaries_config_for_branch

S3_BASE_URL = "https://s3.amazonaws.com/rstudio-ide-build/"
MAX_CONCURRENT = 10
UPLOAD_TIMEOUT = 600 # 10 minutes in seconds


@dataclass
class UploadContext:
    """Context for uploading a file to Cloudsmith."""
    file_config: FileConfig
    file_version: str  # Version with dashes (e.g., "2026.01.0-392")
    cloudsmith_version: str  # Version with + (e.g., "2026.01.0+392")
    cloudsmith_org: str
    target: CloudsmithTarget  # Distribution target with family and version

    @property
    def filename(self) -> str:
        """Get the filename for this upload."""
        return self.file_config.get_filename(self.file_version)

    @property
    def s3_source_path(self) -> str:
        """Get the S3 source path for this upload."""
        return self.file_config.get_s3_source_path(self.file_version)

    @property
    def cloudsmith_repo(self) -> str:
        """Get the Cloudsmith repository path for this upload."""
        return f"{self.cloudsmith_org}/{self.file_config.cloudsmith_namespace}/{self.target.family}/{self.target.version}"


def get_upload_contexts(
    os_version,  # OsVersion object
    pro_version,  # ProVersion object
    current_release_branch: str = "globemaster-allium"
) -> List[UploadContext]:
    # Load unified config from shared location
    config = load_binaries_config_for_branch(current_release_branch)

    cloudsmith_org = config.cloudsmith_org
    if not cloudsmith_org:
        raise ValueError("cloudsmith_org not set in configuration")

    contexts = []

    for file_config in config.files:
        if not file_config.cloudsmith:
            continue

        # Select version based on version_type
        version_obj = pro_version if file_config.is_pro else os_version
        file_version = version_obj.file_version
        cloudsmith_version = version_obj.full_version

        # Generate contexts for each cloudsmith target
        parsed_targets = file_config.cloudsmith.get_parsed_targets()
        for target in parsed_targets:
            contexts.append(UploadContext(
                file_config=file_config,
                file_version=file_version,
                cloudsmith_version=cloudsmith_version,
                cloudsmith_org=cloudsmith_org,
                target=target
            ))

    return contexts


# ============================================================================
# CLI Runner
# ============================================================================

async def run_cli_command(
    cmd: List[str],
    description: str,
    raise_on_error: bool = True
) -> tuple[int, str, str]:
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

async def check_cloudsmith_package_exists(ctx: UploadContext) -> tuple[bool, str, str]:
    owner_repo = f"{ctx.cloudsmith_org}/{ctx.file_config.cloudsmith_namespace}"
    filename = ctx.filename
    cloudsmith_repo = ctx.cloudsmith_repo

    print(f"Checking existence for {filename}")


    cmd = [
        "cloudsmith", "list", "packages",
        owner_repo,
        "--query", f"name:{ctx.file_config.package_name} AND version:{ctx.cloudsmith_version}",
        "--output-format", "json"
    ]

    print(f"  Running: {' '.join(cmd)}")

    _, stdout_text, _ = await run_cli_command(
        cmd,
        description=f"Failed to check Cloudsmith for {filename}",
        raise_on_error=True
    )

    try:
        response = json.loads(stdout_text)

        log_prefix = f"  {ctx.cloudsmith_repo} name:{ctx.file_config.package_name} AND version:{ctx.cloudsmith_version}"
        # Handle both response formats: list or dict with 'data' field
        if isinstance(response, dict):
            # New format with 'data' field and pagination metadata
            packages = response.get('data', [])
            results_total = response.get('meta', {}).get('pagination', {}).get('results_total', 0)
            print(f"{log_prefix} returned {len(packages)} package(s), results_total={results_total}")

            if not packages or results_total == 0:
                print(f"  No packages found matching name and version")
                return False, filename, cloudsmith_repo
        elif isinstance(response, list):
            # Old format: direct list of packages
            packages = response
            print(f"{log_prefix} returned {len(packages)} package(s)")

            if not packages:
                print(f"  No packages found matching name and version")
                return False, filename, cloudsmith_repo
        else:
            error_msg = f"Unexpected response format from Cloudsmith: {type(response)}"
            print(f"ERROR: {error_msg}")
            raise RuntimeError(error_msg)



        # Check if this package matches our target distribution
        # Handle both formats: "ubuntu/jammy" or "ubuntu-jammy"
        target_str = f"{ctx.target.family}/{ctx.target.version}"
        target_str_alt = f"{ctx.target.family}-{ctx.target.version}"

        print(f"Comparing target='{target_str} || {target_str_alt}'")

        # Filter packages to only those in the target distribution
        # The distro_version field typically contains the distribution slug like "ubuntu/jammy" or "el/9"
        matching_packages = []
        for pkg in packages:
            # Try different field names that Cloudsmith might use
            distro = pkg.get('distro', '')
            distro_version = pkg.get('distro_version', '')

            # distro_version might be a string like "ubuntu/jammy" or a dict
            if isinstance(distro_version, dict):
                # If it's a dict, try to extract family and version
                distro_family = distro.get("slug", "")
                distro_ver = distro_version.get("slug", "")
                distro_str = f"{distro_family}/{distro_ver}"
            elif isinstance(distro_version, str):
                distro_str = distro_version
            else:
                continue

            if distro_str == target_str or distro_str == target_str_alt or \
               (ctx.target.family in distro_str and ctx.target.version in distro_str):
                print(f"  ✓ Match found: {distro_str}")
                matching_packages.append(pkg)

        exists = len(matching_packages) > 0
        print(f"Final result: {'EXISTS' if exists else 'NOT FOUND'} ({len(matching_packages)} matching packages)")

        return exists, filename, cloudsmith_repo
    except json.JSONDecodeError as e:
        error_msg = f"Could not parse Cloudsmith response for {filename}: {e}"
        print(f"ERROR: {error_msg}")
        print(f"ERROR: Response was: {stdout_text[:500]}")
        raise RuntimeError(error_msg)


async def verify_cloudsmith_packages(contexts: List[UploadContext]) -> tuple[List[UploadContext], List[tuple[str, str]]]:
    print(f"Checking Cloudsmith for existing packages ({len(contexts)} total)...")

    contexts_to_upload = []
    existing_packages = []

    check_tasks = [
        check_cloudsmith_package_exists(ctx)
        for ctx in contexts
    ]

    results = await asyncio.gather(*check_tasks, return_exceptions=True)

    # Check for any errors in the results - if there are any halt the process
    errors = [r for r in results if isinstance(r, Exception)]
    if errors:
        raise errors[0]

    # Filter to only successful results (all exceptions were already raised above)
    successful_results = cast(
        List[tuple[bool, str, str]],
        [r for r in results if not isinstance(r, Exception)]
    )

    for ctx, (exists, filename, cloudsmith_repo) in zip(contexts, successful_results):
        if exists:
            existing_packages.append((filename, cloudsmith_repo))
        else:
            contexts_to_upload.append(ctx)

    if existing_packages:
        print(f"\nFound {len(existing_packages)} package(s) already in Cloudsmith (will skip):")
        for filename, repo in existing_packages:
            print(f"  ✓ {filename} → {repo}")
        print()

    if contexts_to_upload:
        print(f"{len(contexts_to_upload)} package(s) need to be uploaded.\n")
    else:
        print("All packages already exist in Cloudsmith. Nothing to upload.\n")

    return contexts_to_upload, existing_packages


async def check_s3_object_exists(session: httpx.AsyncClient, s3_base_url: str, ctx: UploadContext) -> tuple[bool, str]:
    """Check if an S3 object exists using HEAD request."""
    url = f"{s3_base_url}{ctx.s3_source_path}"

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


async def verify_all_s3_objects(contexts: List[UploadContext], s3_base_url: str) -> tuple[List[UploadContext], List[str]]:
    """Verify all S3 objects exist before starting downloads. Returns (valid_contexts, missing_urls)."""
    print(f"Pre-checking {len(contexts)} S3 objects...")

    valid_contexts = []
    missing_urls = []

    async with httpx.AsyncClient(timeout=httpx.Timeout(30.0)) as session:
        check_tasks = [
            check_s3_object_exists(session, s3_base_url, ctx)
            for ctx in contexts
        ]

        results = await asyncio.gather(*check_tasks)

        for ctx, (exists, url) in zip(contexts, results):
            if exists:
                valid_contexts.append(ctx)
            else:
                missing_urls.append(url)

    if missing_urls:
        print(f"\nERROR: {len(missing_urls)} S3 object(s) not found:")
        for url in missing_urls:
            print(f"  - {url}")
        print()
    else:
        print(f"All {len(contexts)} S3 objects verified successfully.\n")

    return valid_contexts, missing_urls


# ============================================================================
# Download and Upload Functions
# ============================================================================

async def download_binary_async(session: httpx.AsyncClient, s3_base_url: str, ctx: UploadContext) -> bool:
    """Download binary from S3 using async HTTP."""
    s3_path = ctx.s3_source_path
    filename = ctx.filename
    url = f"{s3_base_url}{s3_path}"
    print(f"Downloading: {url}")

    try:
        async with session.stream("GET", url) as response:
            response.raise_for_status()

            with open(filename, "wb") as f:
                async for chunk in response.aiter_bytes(chunk_size=8192):
                    f.write(chunk)

        if not Path(filename).exists():
            print(f"ERROR: Download failed, file not found: {filename}")
            return False

        print(f"Downloaded: {filename}")
        return True

    except httpx.HTTPError as e:
        print(f"ERROR: Failed to download {url}: {e}")
        return False


async def upload_to_cloudsmith_async(ctx: UploadContext, dry_run: bool) -> bool:
    """Upload binary to Cloudsmith using async subprocess."""
    filename = ctx.filename
    cloudsmith_repo = ctx.cloudsmith_repo
    package_type = ctx.file_config.file_type

    cmd = ["cloudsmith", "push", package_type, "--verbose"]

    if dry_run:
        cmd.append("--dry-run")
        print(f"DRY-RUN: Simulating upload of {filename} to {cloudsmith_repo}")
        print(f"DRY-RUN: No actual upload will be performed")
    else:
        print(f"LIVE UPLOAD: {filename} to {cloudsmith_repo}")
        print(f"WARNING: This will perform an actual upload to Cloudsmith")

    cmd.extend([cloudsmith_repo, filename])

    print(f"Running command: {' '.join(cmd)}")

    try:
        returncode, stdout_text, _ = await run_cli_command(
            cmd,
            description=f"Failed to upload {filename}",
            raise_on_error=False
        )

        if returncode != 0:
            return False

        if stdout_text:
            print(stdout_text)

        return True

    except Exception as e:
        print(f"ERROR: Unexpected error uploading {filename}: {e}")
        return False


async def process_upload_context_async(
    session: httpx.AsyncClient,
    ctx: UploadContext,
    s3_base_url: str,
    dry_run: bool,
    semaphore: asyncio.Semaphore
) -> tuple[bool, UploadContext]:
    """Process a single upload context (download + upload) with concurrency control."""
    async with semaphore:
        if not await download_binary_async(session, s3_base_url, ctx):
            return False, ctx

        if not await upload_to_cloudsmith_async(ctx, dry_run):
            return False, ctx

        return True, ctx


async def process_all_uploads(contexts: List[UploadContext], s3_base_url: str, dry_run: bool) -> tuple[int, int]:
    """Process all upload contexts concurrently."""
    semaphore = asyncio.Semaphore(MAX_CONCURRENT)
    success_count = 0
    failure_count = 0

    async with httpx.AsyncClient(timeout=httpx.Timeout(UPLOAD_TIMEOUT)) as session:
        async_tasks = [
            process_upload_context_async(session, ctx, s3_base_url, dry_run, semaphore)
            for ctx in contexts
        ]

        for i, coro in enumerate(asyncio.as_completed(async_tasks), 1):
            success, ctx = await coro

            if success:
                filename = ctx.filename
                cloudsmith_repo = ctx.cloudsmith_repo
                print(f"SUCCESS ({i}/{len(contexts)}): {filename} -> {cloudsmith_repo}")
                success_count += 1
            else:
                filename = ctx.filename
                print(f"FAILED ({i}/{len(contexts)}): {filename}")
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
        required=True,
        help="Current release branch (e.g., globemaster-allium)"
    )
    parser.add_argument(
        "--dry-run",
        action="store_true",
        help="Download binaries and check repo validity but don't upload"
    )

    args = parser.parse_args()

    # Validate CLOUDSMITH_API_KEY is always set (required even for dry-run)
    import os
    api_key = os.environ.get('CLOUDSMITH_API_KEY')
    if not api_key:
        print("ERROR: CLOUDSMITH_API_KEY environment variable must be set")
        print("The Cloudsmith CLI requires authentication even for dry-run operations")
        return 1

    if args.dry_run:
        print("INFO: Running in DRY-RUN mode - no actual uploads will be performed")
        print("INFO: CLOUDSMITH_API_KEY is set - authenticated for dry-run checks")
    else:
        print("INFO: Running in LIVE mode - binaries will be uploaded")
        print("INFO: CLOUDSMITH_API_KEY is set - authenticated for upload")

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
        contexts = get_upload_contexts(os_parsed, pro_parsed, args.current_release_branch)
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

    print(f"Processing {len(contexts)} binaries with {MAX_CONCURRENT} concurrent workers")

    # Pre-check all S3 objects exist
    valid_contexts, missing_urls = asyncio.run(
        verify_all_s3_objects(contexts, S3_BASE_URL)
    )

    if missing_urls:
        print(f"ERROR: Cannot proceed with upload. {len(missing_urls)} S3 object(s) are missing.")
        return 1

    # Check which packages already exist in Cloudsmith
    try:
        contexts_to_upload, existing_packages = asyncio.run(
            verify_cloudsmith_packages(valid_contexts)
        )
    except RuntimeError as e:
        print(f"ERROR: Cannot proceed with upload. Cloudsmith package verification failed.")
        return 1

    if not contexts_to_upload:
        print("All packages already exist in Cloudsmith. Nothing to do.")
        return 0

    # Process all upload contexts
    success_count, failure_count = asyncio.run(
        process_all_uploads(contexts_to_upload, S3_BASE_URL, args.dry_run)
    )

    print(f"\n{'='*70}")
    print(f"Summary: {success_count} succeeded, {failure_count} failed, {len(existing_packages)} skipped (already in Cloudsmith)")
    print(f"{'='*70}")

    return 0 if failure_count == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
