#!/usr/bin/env python3
"""
Copy Release Artifacts Script

Copies RStudio release binaries from rstudio-ide-build to public release buckets
(rstudio-server and rstudio-desktop), updates current.ver, and copies debug symbols.
"""

import argparse
import subprocess
import sys
import tempfile
from dataclasses import dataclass
from pathlib import Path
from typing import List

from pydantic import ValidationError

# Import version utilities and shared config models
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from version_utils import parse_os_version, parse_pro_version
from binaries.binaries_config import (
    BinariesConfig,
    FileConfig,
    load_binaries_config_for_branch,
)


@dataclass
class DeploymentContext:
    """Context for deploying a file to S3."""
    file_config: FileConfig
    file_version: str  # Version with dashes (e.g., "2026.01.0-392")
    dest_bucket: str

    @property
    def s3_source_path(self) -> str:
        """Get the S3 source path for this deployment."""
        return self.file_config.get_s3_source_path(self.file_version)

    @property
    def s3_dest_path(self) -> str:
        """Get the S3 destination path for this deployment."""
        return self.file_config.get_stable_release_dest_path(self.file_version)

    @property
    def filename(self) -> str:
        """Get the filename for this deployment."""
        return self.file_config.get_filename(self.file_version)


def run_aws_command(cmd: List[str], dry_run: bool, allow_missing: bool = False) -> bool:
    if dry_run:
        cmd = cmd + ["--dryrun"]

    result = subprocess.run(cmd, capture_output=True, text=True)

    if result.returncode == 0:
        # Print stdout if there's any (useful for listings)
        if result.stdout.strip():
            print(result.stdout.strip())
        return True
    else:
        # Check for "missing file" scenarios if allowed
        if allow_missing and ("does not exist" in result.stderr or "NoSuchKey" in result.stderr or "AccessDenied" in result.stderr):
            print("⊘ Not found or access denied (this is OK)")
            return True

        # Print error output
        print(f"Command failed with exit code {result.returncode}", file=sys.stderr)
        if result.stderr.strip():
            print(result.stderr.strip(), file=sys.stderr)
        else:
            print("(No error message in stderr)", file=sys.stderr)
        if result.stdout.strip():
            print(f"stdout: {result.stdout.strip()}", file=sys.stderr)
        return False


def get_deployment_contexts(
    config: BinariesConfig,
    os_version: str,
    pro_version: str
) -> List[DeploymentContext]:
    contexts = []

    # Parse versions for file path generation
    os_ver = parse_os_version(os_version)
    pro_ver = parse_pro_version(pro_version)

    for file_config in config.files:
        # Select version based on version_type
        file_version = pro_ver.file_version if file_config.is_pro else os_ver.file_version

        contexts.append(DeploymentContext(
            file_config=file_config,
            file_version=file_version,
            dest_bucket=file_config.destination_bucket
        ))

    return contexts


def verify_all_source_objects(
    source_bucket: str,
    deployments: List[DeploymentContext]
) -> bool:
    """Verify all source objects exist using AWS CLI."""
    all_exist = True
    for ctx in deployments:
        print(f"Verifying: s3://{source_bucket}/{ctx.s3_source_path}")
        cmd = ["aws", "s3", "ls", f"s3://{source_bucket}/{ctx.s3_source_path}"]
        if not run_aws_command(cmd, dry_run=False):
            print(f"ERROR: Source file does not exist: s3://{source_bucket}/{ctx.s3_source_path}", file=sys.stderr)
            all_exist = False

    return all_exist


def process_deployments(
    source_bucket: str,
    deployments: List[DeploymentContext],
    dry_run: bool
) -> bool:
    """Copy all deployment files to their destinations using AWS CLI."""
    print(f"\nDeploying {len(deployments)} files...")

    failed = []
    for i, ctx in enumerate(deployments, 1):
        source_uri = f"s3://{source_bucket}/{ctx.s3_source_path}"
        dest_uri = f"s3://{ctx.dest_bucket}/{ctx.s3_dest_path}"

        print(f"[{i}/{len(deployments)}] Copying: {source_uri} -> {dest_uri}")
        cmd = ["aws", "s3", "cp", source_uri, dest_uri, "--acl", "public-read"]

        if not run_aws_command(cmd, dry_run):
            failed.append(ctx.s3_dest_path)

    if failed:
        print(f"\nERROR: {len(failed)} files failed to copy:")
        for key in failed:
            print(f"  - {key}")
        return False

    print(f"\n✓ Successfully deployed {len(deployments)} files")
    return True


def update_current_version_file(
    server_bucket: str,
    desktop_bucket: str,
    pro_version: str,
    dry_run: bool
) -> bool:
    """Update current.ver file in release buckets using AWS CLI."""
    print(f"\nUpdating current.ver to {pro_version}...")

    success = True
    with tempfile.NamedTemporaryFile(mode='w', suffix='.ver') as f:
        f.write(pro_version)
        f.flush()

        for bucket in [server_bucket, desktop_bucket]:
            print(f"Uploading to s3://{bucket}/current.ver")
            cmd = ["aws", "s3", "cp", f.name, f"s3://{bucket}/current.ver", "--acl", "public-read"]
            if not run_aws_command(cmd, dry_run):
                success = False

    return success


def copy_debug_symbols(
    debug_source_bucket: str,
    debug_dest_bucket: str,
    os_version: str,
    pro_version: str,
    dry_run: bool
) -> bool:
    """Copy debug symbols to persistent storage using AWS CLI recursive copy."""
    print(f"\nCopying debug symbols...")

    for version in [os_version, pro_version]:
        print(f"Copying debug symbols for {version}: s3://{debug_source_bucket}/{version}/ -> s3://{debug_dest_bucket}/{version}/")
        cmd = [
            "aws", "s3", "cp", "--recursive",
            f"s3://{debug_source_bucket}/{version}/",
            f"s3://{debug_dest_bucket}/{version}/"
        ]

        if not run_aws_command(cmd, dry_run, allow_missing=True):
            print(f"Failed to copy debug symbols for {version}", file=sys.stderr)
            return False

    print("✓ Debug symbols copied successfully")
    return True 


def run_deployment(args) -> bool:
    """Execute the deployment."""
    # Validate version strings
    try:
        parse_os_version(args.os_version)
        parse_pro_version(args.pro_version)
    except ValueError as e:
        print(f"ERROR: Invalid version format: {e}")
        return False

    # Load configuration
    try:
        config = load_binaries_config_for_branch(args.current_release_branch)
    except (FileNotFoundError, ValidationError) as e:
        print(f"ERROR: Failed to load configuration: {e}")
        return False

    print(f"Stable Release Deployment")
    print(f"========================")
    print(f"Branch: {args.current_release_branch}")
    print(f"OSS Version: {args.os_version}")
    print(f"Pro Version: {args.pro_version}")
    print(f"Dry Run: {args.dry_run}")
    print()

    # Generate deployments
    deployments = get_deployment_contexts(config, args.os_version, args.pro_version)
    print(f"Generated {len(deployments)} deployments")

    # Verify all source files exist
    if not verify_all_source_objects(config.s3_source_bucket, deployments):
        print("\nERROR: One or more source files are missing. Aborting deployment.")
        return False

    # Process deployments
    if not process_deployments(config.s3_source_bucket, deployments, args.dry_run):
        print("\nERROR: Deployment failed during file copy. Aborting.")
        return False

    # Update current.ver
    if not update_current_version_file(
        config.s3_server_release_bucket,
        config.s3_desktop_release_bucket,
        args.pro_version,
        args.dry_run
    ):
        print("\nERROR: Failed to update current.ver. Aborting.")
        return False

    # Copy debug symbols
    if not copy_debug_symbols(
        config.s3_debug_source_bucket,
        config.s3_debug_dest_bucket,
        args.os_version,
        args.pro_version,
        args.dry_run
    ):
        print("\nERROR: Failed to copy debug symbols. Aborting.")
        return False

    print("\n✓ Deployment completed successfully")
    return True


def main():
    """Main entry point."""
    parser = argparse.ArgumentParser(
        description="Deploy RStudio release binaries to stable release buckets"
    )
    parser.add_argument(
        "--os-version",
        required=True,
        help="OSS version (e.g., 2026.01.0+392)"
    )
    parser.add_argument(
        "--pro-version",
        required=True,
        help="Pro version (e.g., 2026.01.0+392.pro5)"
    )
    parser.add_argument(
        "--current-release-branch",
        required=True,
        help="Current release branch name"
    )
    parser.add_argument(
        "--dry-run",
        action="store_true",
        help="Show what would be done without making changes"
    )

    args = parser.parse_args()

    success = run_deployment(args)
    sys.exit(0 if success else 1)


if __name__ == "__main__":
    main()
