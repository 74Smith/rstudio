#!/usr/bin/env python3
"""
Tests for update_versions.py

These tests run against the real rstudio-docker-products repository.
The repo is reset to a clean state before each test.
"""
import os
import pytest
import subprocess
import sys
from pathlib import Path
from unittest.mock import patch

# Add parent directory to path to import version_utils
sys.path.insert(0, str(Path(__file__).parent.parent.parent))

from version_utils import parse_pro_version
from update_versions import (
    update_versions,
    update_justfile,
    update_docker_bake_hcl,
    update_readme_tags,
    update_dockerfile_labels,
    update_license_manager_version,
)


# Get repository path from environment variable or use default relative path
# In GitHub Actions, this should be set to the checked out repo path
# Locally, set DOCKER_PRODUCTS_REPO to point to your local clone
REPO_PATH = Path(os.environ.get('DOCKER_PRODUCTS_REPO', 'rstudio-docker-products'))


def reset_repo():
    """Reset the docker-products repository to a clean state."""
    if not REPO_PATH.exists():
        pytest.skip(f"Repository not found at {REPO_PATH}")

    # Reset any changes and clean untracked files
    subprocess.run(['git', 'reset', '--hard', 'HEAD'],
                   cwd=REPO_PATH, check=True)
    subprocess.run(['git', 'clean', '-fd'], cwd=REPO_PATH, check=True)


@pytest.fixture(autouse=True)
def clean_repo():
    """Automatically reset repo before and after each test."""
    reset_repo()
    yield
    reset_repo()


def test_parse_pro_version():
    """Test version parsing using version_utils."""
    parsed = parse_pro_version("2026.01.0+392.pro5")
    assert parsed.short_version == "2026.01.0"
    assert parsed.full_version == "2026.01.0+392.pro5"
    assert parsed.build_number == 392
    assert parsed.pro_number == 5

    parsed = parse_pro_version("2025.12.5+715.pro3")
    assert parsed.short_version == "2025.12.5"
    assert parsed.full_version == "2025.12.5+715.pro3"


def test_parse_pro_version_invalid():
    """Test that invalid version format raises error."""
    with pytest.raises(ValueError):
        parse_pro_version("invalid-version")


def test_update_justfile():
    """Test updating RSW_VERSION in Justfile."""
    justfile = REPO_PATH / "Justfile"
    assert justfile.exists(), "Justfile not found in repo"

    result = update_justfile(REPO_PATH, "2027.03.1+500.pro7")

    assert result is True
    content = justfile.read_text()
    assert 'RSW_VERSION := "2027.03.1+500.pro7"' in content


def test_update_docker_bake_hcl():
    """Test updating WORKBENCH_VERSION in docker-bake.hcl."""
    bake_file = REPO_PATH / "docker-bake.hcl"
    assert bake_file.exists(), "docker-bake.hcl not found in repo"

    result = update_docker_bake_hcl(REPO_PATH, "2027.03.1+500.pro7")

    assert result is True
    content = bake_file.read_text()
    assert 'default = "2027.03.1+500.pro7"' in content


def test_update_readme_tags():
    """Test updating version tags in README files."""
    readme = REPO_PATH / "r-session-complete" / "README.md"
    assert readme.exists(), "r-session-complete README not found"

    result = update_readme_tags(
        REPO_PATH, "r-session-complete/README.md", "2027.03.1")

    assert result is True
    content = readme.read_text()
    assert 'jammy-2027.03.1' in content
    assert 'ubuntu2204-2027.03.1' in content


def test_update_dockerfile_labels():
    """Test updating version label in Azure ML Dockerfile."""
    dockerfile = REPO_PATH / "workbench-for-microsoft-azure-ml" / "Dockerfile.ubuntu2204"
    assert dockerfile.exists(), "Azure ML Dockerfile not found"

    result = update_dockerfile_labels(REPO_PATH, "2027.03.1+500.pro7")

    assert result is True
    content = dockerfile.read_text()
    assert "org.opencontainers.image.version='2027.03.1+500.pro7'" in content


def test_update_license_manager_version():
    """Test updating license manager version in workbench README."""
    readme = REPO_PATH / "workbench" / "README.md"
    assert readme.exists(), "workbench README not found"

    result = update_license_manager_version(REPO_PATH, "2027.03.1+800.pro3")

    assert result is True
    content = readme.read_text()
    assert "RStudio License Manager 2027.03.1+800.pro3" in content


def test_update_versions_full():
    """Test full update of all version references."""
    # Patch REPO_PATH to point to the real repo
    with patch('update_versions.REPO_PATH', str(REPO_PATH)):
        result = update_versions("2027.03.1+500.pro7", "2027.03.1+800.pro3")

    assert result is True

    # Verify Justfile
    justfile = REPO_PATH / "Justfile"
    assert 'RSW_VERSION := "2027.03.1+500.pro7"' in justfile.read_text()

    # Verify docker-bake.hcl
    bake_file = REPO_PATH / "docker-bake.hcl"
    assert 'default = "2027.03.1+500.pro7"' in bake_file.read_text()

    # Verify READMEs have updated tags
    rsession_readme = REPO_PATH / "r-session-complete" / "README.md"
    assert 'jammy-2027.03.1' in rsession_readme.read_text()

    session_init_readme = REPO_PATH / "workbench-session-init" / "README.md"
    assert 'jammy-2027.03.1' in session_init_readme.read_text()

    workbench_readme = REPO_PATH / "workbench" / "README.md"
    assert 'jammy-2027.03.1' in workbench_readme.read_text()

    # Verify Dockerfile label
    dockerfile = REPO_PATH / "workbench-for-microsoft-azure-ml" / "Dockerfile.ubuntu2204"
    assert "org.opencontainers.image.version='2027.03.1+500.pro7'" in dockerfile.read_text()

    # Verify license manager version
    assert "RStudio License Manager 2027.03.1+800.pro3" in workbench_readme.read_text()


def test_update_versions_with_different_license_manager():
    """Test that license manager version can be different from pro version."""
    with patch('update_versions.REPO_PATH', str(REPO_PATH)):
        result = update_versions("2027.03.1+500.pro7", "2026.12.0+600.pro4")

    assert result is True

    # Verify pro version in Justfile
    justfile = REPO_PATH / "Justfile"
    assert 'RSW_VERSION := "2027.03.1+500.pro7"' in justfile.read_text()

    # Verify license manager version is different
    workbench_readme = REPO_PATH / "workbench" / "README.md"
    assert "RStudio License Manager 2026.12.0+600.pro4" in workbench_readme.read_text()


def test_repo_exists():
    """Test that the real repository exists and is accessible."""
    assert REPO_PATH.exists(), f"Repository not found at {REPO_PATH}"
    assert (REPO_PATH / ".git").exists(), f"Not a git repository: {REPO_PATH}"
    assert (REPO_PATH / "Justfile").exists(), "Justfile not found"
    assert (REPO_PATH / "docker-bake.hcl").exists(), "docker-bake.hcl not found"


if __name__ == "__main__":
    pytest.main([__file__, "-v"])
