#!/usr/bin/env python3
"""
Unit tests for copy_release_artifacts.py

These tests validate the functionality without making actual S3 calls.
"""

import pytest
from pathlib import Path
from pydantic import ValidationError

import sys

# Import shared config models and utilities
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from binaries.binaries_config import (
    CloudsmithConfig,
    FileConfig,
    BinariesConfig,
)
from copy_release_artifacts import (
    DeploymentContext,
    get_deployment_contexts,
)


class TestPydanticModels:
    """Test that Pydantic models validate correctly."""

    def test_cloudsmith_config_valid(self):
        """Test CloudsmithConfig model with valid data."""
        config = CloudsmithConfig(
            targets=["jammy", "noble"]
        )
        assert len(config.targets) == 2

    def test_file_config_valid_basic(self):
        """Test FileConfig model with basic config."""
        file_config = FileConfig(
            product_type="server",
            platform="jammy",
            arch="amd64",
            package_name="rstudio-server",
            filename_template="rstudio-server-{version}-amd64.deb"
        )
        assert file_config.product_type == "server"
        assert file_config.platform == "jammy"
        assert file_config.package_name == "rstudio-server"

    def test_file_config_with_cloudsmith(self):
        """Test FileConfig with cloudsmith."""
        file_config = FileConfig(
            product_type="server",
            platform="jammy",
            arch="amd64",
            package_name="rstudio-server",
            filename_template="rstudio-server-{version}-amd64.deb",
            cloudsmith=CloudsmithConfig(
                targets=["jammy", "noble"]
            )
        )
        assert file_config.cloudsmith is not None

    def test_file_config_missing_required_field(self):
        """Test FileConfig fails with missing required field."""
        with pytest.raises(ValidationError):
            FileConfig(
                product_type="server",
                platform="jammy"
                # Missing required fields
            )

    def test_binaries_config_valid(self):
        """Test BinariesConfig model with valid data."""
        config = BinariesConfig(
            s3_source_bucket="rstudio-ide-build",
            s3_server_release_bucket="rstudio-server",
            s3_desktop_release_bucket="rstudio-desktop",
            s3_debug_source_bucket="rstudio-debug-symbols",
            s3_debug_dest_bucket="rstudio-dbginfo",
            cloudsmith_org="posit",
            files=[
                FileConfig(
                    product_type="server",
                    platform="jammy",
                    arch="amd64",
                    package_name="rstudio-server",
                    filename_template="rstudio-server-{version}-amd64.deb"
                )
            ]
        )
        assert config.s3_source_bucket == "rstudio-ide-build"
        assert len(config.files) == 1

    def test_deployment_context_methods(self):
        """Test DeploymentContext delegation methods."""
        file_config = FileConfig(
            product_type="server",
            platform="jammy",
            arch="amd64",
            package_name="rstudio-server",
            filename_template="rstudio-server-{version}-amd64.deb"
        )
        deployment = DeploymentContext(
            file_config=file_config,
            file_version="2026.01.0-392",
            dest_bucket="rstudio-server"
        )
        assert deployment.s3_source_path == "server/jammy/amd64/rstudio-server-2026.01.0-392-amd64.deb"
        assert deployment.s3_dest_path == "server/jammy/amd64/rstudio-server-2026.01.0-392-amd64.deb"
        assert deployment.filename == "rstudio-server-2026.01.0-392-amd64.deb"
        assert deployment.dest_bucket == "rstudio-server"


class TestDeploymentGeneration:
    """Test deployment generation from configuration."""

    def test_basic_deployment_generation(self):
        """Test basic deployment generation."""
        config = BinariesConfig(
            s3_source_bucket="rstudio-ide-build",
            s3_server_release_bucket="rstudio-server",
            s3_desktop_release_bucket="rstudio-desktop",
            s3_debug_source_bucket="rstudio-debug-symbols",
            s3_debug_dest_bucket="rstudio-dbginfo",
            files=[
                FileConfig(
                    product_type="server",
                    platform="jammy",
                    arch="amd64",
                    package_name="rstudio-server",
                    filename_template="rstudio-server-{version}-amd64.deb"
                )
            ]
        )

        os_version = "2026.01.0+392"
        pro_version = "2026.01.0+392.pro5"

        deployments = get_deployment_contexts(config, os_version, pro_version)

        assert len(deployments) == 1
        assert deployments[0].s3_source_path == "server/jammy/amd64/rstudio-server-2026.01.0-392-amd64.deb"
        assert deployments[0].dest_bucket == "rstudio-server"
        assert deployments[0].s3_dest_path == "server/jammy/amd64/rstudio-server-2026.01.0-392-amd64.deb"

    def test_pro_version_usage(self):
        """Test that pro version is used for pro files."""
        config = BinariesConfig(
            s3_source_bucket="rstudio-ide-build",
            s3_server_release_bucket="rstudio-server",
            s3_desktop_release_bucket="rstudio-desktop",
            s3_debug_source_bucket="rstudio-debug-symbols",
            s3_debug_dest_bucket="rstudio-dbginfo",
            files=[
                FileConfig(
                    product_type="server",
                    platform="jammy",
                    arch="amd64",
                    package_name="rstudio-workbench",
                    filename_template="rstudio-workbench-{version}-amd64.deb"
                )
            ]
        )

        os_version = "2026.01.0+392"
        pro_version = "2026.01.0+392.pro5"

        deployments = get_deployment_contexts(config, os_version, pro_version)

        assert len(deployments) == 1
        assert "392.pro5" in deployments[0].s3_source_path
        assert "rstudio-workbench" in deployments[0].s3_source_path

    def test_oss_version_usage(self):
        """Test that oss version is used for oss files."""
        config = BinariesConfig(
            s3_source_bucket="rstudio-ide-build",
            s3_server_release_bucket="rstudio-server",
            s3_desktop_release_bucket="rstudio-desktop",
            s3_debug_source_bucket="rstudio-debug-symbols",
            s3_debug_dest_bucket="rstudio-dbginfo",
            files=[
                FileConfig(
                    product_type="server",
                    platform="jammy",
                    arch="amd64",
                    package_name="rstudio-server",
                    filename_template="rstudio-server-{version}-amd64.deb"
                )
            ]
        )

        os_version = "2026.01.0+392"
        pro_version = "2026.01.0+392.pro5"

        deployments = get_deployment_contexts(config, os_version, pro_version)

        assert len(deployments) == 1
        assert "2026.01.0-392" in deployments[0].s3_source_path
        assert "pro" not in deployments[0].s3_source_path

    def test_file_without_arch(self):
        """Test deployment generation for files without arch (Windows/macOS)."""
        config = BinariesConfig(
            s3_source_bucket="rstudio-ide-build",
            s3_server_release_bucket="rstudio-server",
            s3_desktop_release_bucket="rstudio-desktop",
            s3_debug_source_bucket="rstudio-debug-symbols",
            s3_debug_dest_bucket="rstudio-dbginfo",
            files=[
                FileConfig(
                    product_type="electron",
                    platform="windows",
                    arch=None,
                    package_name="rstudio",
                    filename_template="RStudio-{version}.exe"
                )
            ]
        )

        os_version = "2026.01.0+392"
        pro_version = "2026.01.0+392.pro5"

        deployments = get_deployment_contexts(config, os_version, pro_version)

        assert len(deployments) == 1
        assert deployments[0].s3_source_path == "electron/windows/RStudio-2026.01.0-392.exe"
        assert deployments[0].s3_dest_path == "electron/windows/RStudio-2026.01.0-392.exe"

    def test_custom_destination_path(self):
        """Test deployment with custom destination path prefix (SELinux)."""
        config = BinariesConfig(
            s3_source_bucket="rstudio-ide-build",
            s3_server_release_bucket="rstudio-server",
            s3_desktop_release_bucket="rstudio-desktop",
            s3_debug_source_bucket="rstudio-debug-symbols",
            s3_debug_dest_bucket="rstudio-dbginfo",
            files=[
                FileConfig(
                    product_type="selinux",
                    platform="jammy",
                    arch="all",
                    package_name="rstudio-workbench-selinux",
                    filename_template="rstudio-workbench-selinux-jammy-{version}-all.deb",
                    destination_path_prefix="server"
                )
            ]
        )

        os_version = "2026.01.0+392"
        pro_version = "2026.01.0+392.pro5"

        deployments = get_deployment_contexts(config, os_version, pro_version)

        assert len(deployments) == 1
        assert deployments[0].s3_source_path == "selinux/jammy/all/rstudio-workbench-selinux-jammy-2026.01.0-392.pro5-all.deb"
        assert deployments[0].s3_dest_path == "server/jammy/all/rstudio-workbench-selinux-jammy-2026.01.0-392.pro5-all.deb"

    def test_multiple_files(self):
        """Test deployment generation with multiple files."""
        config = BinariesConfig(
            s3_source_bucket="rstudio-ide-build",
            s3_server_release_bucket="rstudio-server",
            s3_desktop_release_bucket="rstudio-desktop",
            s3_debug_source_bucket="rstudio-debug-symbols",
            s3_debug_dest_bucket="rstudio-dbginfo",
            files=[
                FileConfig(
                    product_type="server",
                    platform="jammy",
                    arch="amd64",
                    package_name="rstudio-server",
                    filename_template="rstudio-server-{version}-amd64.deb"
                ),
                FileConfig(
                    product_type="electron",
                    platform="windows",
                    arch=None,
                    package_name="rstudio",
                    filename_template="RStudio-{version}.exe"
                )
            ]
        )

        os_version = "2026.01.0+392"
        pro_version = "2026.01.0+392.pro5"

        deployments = get_deployment_contexts(config, os_version, pro_version)

        assert len(deployments) == 2


# Note: Configuration loading tests are now in binaries_config_tests.py
# since the load_binaries_config function is shared across multiple tools
