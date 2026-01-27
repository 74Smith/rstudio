#!/usr/bin/env python3
"""
Update Workbench version references in rstudio-docker-products for a release.
"""
import argparse
import os
import re
import sys
from pathlib import Path

# Add parent directory to path to import version_utils
sys.path.insert(0, str(Path(__file__).parent.parent.parent))
from version_utils import parse_pro_version

# Constants - can be overridden by REPO_PATH environment variable
REPO_PATH = os.environ.get('REPO_PATH', 'rstudio-docker-products')


def update_justfile(repo_path: Path, pro_version: str) -> bool:
    """Update RSW_VERSION in Justfile."""
    justfile = repo_path / "Justfile"

    if not justfile.exists():
        print(f"Error: {justfile} does not exist")
        return False

    content = justfile.read_text()

    # Update RSW_VERSION line
    updated_content = re.sub(
        r'RSW_VERSION := ".*?"',
        f'RSW_VERSION := "{pro_version}"',
        content
    )

    if content == updated_content:
        print(f"Warning: No changes made to {justfile}")
        return False

    justfile.write_text(updated_content)
    print(f"✓ Updated Justfile with RSW_VERSION = {pro_version}")
    return True


def update_docker_bake_hcl(repo_path: Path, pro_version: str) -> bool:
    """Update WORKBENCH_VERSION in docker-bake.hcl."""
    bake_file = repo_path / "docker-bake.hcl"

    if not bake_file.exists():
        print(f"Error: {bake_file} does not exist")
        return False

    content = bake_file.read_text()

    # Update WORKBENCH_VERSION default value
    updated_content = re.sub(
        r'(variable WORKBENCH_VERSION \{[^}]*default = )".*?"',
        f'\\1"{pro_version}"',
        content,
        flags=re.DOTALL
    )

    if content == updated_content:
        print(f"Warning: No changes made to {bake_file}")
        return False

    bake_file.write_text(updated_content)
    print(f"✓ Updated docker-bake.hcl with WORKBENCH_VERSION = {pro_version}")
    return True


def update_readme_tags(repo_path: Path, readme_path: str, short_version: str) -> bool:
    """
    Update version tags in README.md files.

    Args:
        repo_path: Path to the docker-products repo
        readme_path: Relative path to the README file
        short_version: Short version (e.g., 2026.01.0)
    """
    readme = repo_path / readme_path

    if not readme.exists():
        print(f"Error: {readme} does not exist")
        return False

    content = readme.read_text()

    # Replace version tags in the format: jammy-YYYY.MM.P or ubuntu2204-YYYY.MM.P
    updated_content = re.sub(
        r'(jammy|ubuntu2204)-\d{4}\.\d{2}\.\d+',
        f'\\1-{short_version}',
        content
    )

    if content == updated_content:
        print(f"Warning: No changes made to {readme}")
        return False

    readme.write_text(updated_content)
    print(f"✓ Updated {readme_path} with version tags {short_version}")
    return True


def update_dockerfile_labels(repo_path: Path, pro_version: str) -> bool:
    """Update version label in Azure ML Dockerfile."""
    dockerfile = repo_path / "workbench-for-microsoft-azure-ml" / "Dockerfile.ubuntu2204"

    if not dockerfile.exists():
        print(f"Error: {dockerfile} does not exist")
        return False

    content = dockerfile.read_text()

    # Update org.opencontainers.image.version label
    updated_content = re.sub(
        r"(org\.opencontainers\.image\.version=)'.*?'",
        f"\\1'{pro_version}'",
        content
    )

    if content == updated_content:
        print(f"Warning: No changes made to {dockerfile}")
        return False

    dockerfile.write_text(updated_content)
    print(f"✓ Updated Dockerfile.ubuntu2204 with version label {pro_version}")
    return True


def update_license_manager_version(repo_path: Path, license_manager_version: str) -> bool:
    """Update license manager version example in workbench README.

    Args:
        repo_path: Path to the docker-products repo
        license_manager_version: Full license manager version (e.g., 2026.01.0+764.pro1)
    """
    readme = repo_path / "workbench" / "README.md"

    if not readme.exists():
        print(f"Error: {readme} does not exist")
        return False

    content = readme.read_text()

    # Update the license manager version in the example output
    # This appears in a code block showing example output
    updated_content = re.sub(
        r'RStudio License Manager \d{4}\.\d{2}\.\d+\+\d+\.pro\d+',
        f'RStudio License Manager {license_manager_version}',
        content
    )

    if content == updated_content:
        print(
            f"Warning: No changes made to license manager version in {readme}")
        return False

    readme.write_text(updated_content)
    print(f"✓ Updated workbench/README.md with license manager version {license_manager_version}")
    return True


def update_versions(pro_version: str, license_manager_version: str) -> bool:
    """
    Update all version references in docker-products.

    Args:
        pro_version: Pro version (e.g., 2026.01.0+392.pro5)
        license_manager_version: License Manager version (e.g., 2026.01.0+764.pro1)

    Returns:
        True if all files were updated successfully
    """
    repo_path = Path(REPO_PATH)

    if not repo_path.exists():
        print(f"Error: Repository path {repo_path} does not exist")
        return False

    # Parse versions using version_utils
    parsed_pro = parse_pro_version(pro_version)
    short_version = parsed_pro.short_version

    # Track success of all updates
    all_success = True

    # Update each file
    all_success &= update_justfile(repo_path, pro_version)
    all_success &= update_docker_bake_hcl(repo_path, pro_version)
    all_success &= update_readme_tags(
        repo_path, "r-session-complete/README.md", short_version)
    all_success &= update_dockerfile_labels(repo_path, pro_version)
    all_success &= update_readme_tags(
        repo_path, "workbench-session-init/README.md", short_version)
    all_success &= update_readme_tags(
        repo_path, "workbench/README.md", short_version)
    all_success &= update_license_manager_version(repo_path, license_manager_version)

    if all_success:
        print("\nAll version references updated successfully")
    else:
        print("\nSome updates failed or had no changes")

    return all_success


def main():
    """Main entry point for the script."""
    parser = argparse.ArgumentParser(
        description="Update version references in rstudio-docker-products for release"
    )
    parser.add_argument(
        "--pro-version",
        required=True,
        help="Pro version (e.g., 2026.01.0+392.pro5)"
    )
    parser.add_argument(
        "--license-manager-version",
        required=True,
        help="License Manager version (e.g., 2026.01.0+764.pro1)"
    )

    args = parser.parse_args()

    success = update_versions(args.pro_version, args.license_manager_version)

    if not success:
        sys.exit(1)


if __name__ == "__main__":
    main()
