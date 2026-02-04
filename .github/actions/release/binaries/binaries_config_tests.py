#!/usr/bin/env python3
"""
Unit tests for binaries_config.py

These tests validate the Pydantic models used for release binary configuration.
"""

import json
import pytest
from pathlib import Path
from pydantic import ValidationError

from binaries_config import (
    CloudsmithTarget,
    CloudsmithConfig,
    FileConfig,
    BinariesConfig,
    get_config_path,
    load_binaries_config,
    load_binaries_config_for_branch,
)


class TestCloudsmithTarget:
    """Test CloudsmithTarget model."""

    def test_parse_target_valid(self):
        """Test parsing valid target string."""
        target = CloudsmithTarget.parse_target("ubuntu/jammy")
        assert target.family == "ubuntu"
        assert target.version == "jammy"

    def test_parse_target_with_numeric_version(self):
        """Test parsing target with numeric version."""
        target = CloudsmithTarget.parse_target("el/9")
        assert target.family == "el"
        assert target.version == "9"

    def test_parse_target_invalid_format(self):
        """Test that targets without '/' raise ValueError."""
        with pytest.raises(ValueError, match="must be in 'family/version' format"):
            CloudsmithTarget.parse_target("jammy")

    def test_parse_target_with_multiple_slashes(self):
        """Test parsing target with version containing slash."""
        target = CloudsmithTarget.parse_target("opensuse/15.6")
        assert target.family == "opensuse"
        assert target.version == "15.6"


class TestCloudsmithConfig:
    """Test CloudsmithConfig model."""

    def test_valid(self):
        """Test with valid data."""
        config = CloudsmithConfig(
            targets=["ubuntu/jammy", "ubuntu/noble"]
        )
        assert len(config.targets) == 2
        assert "ubuntu/jammy" in config.targets

    def test_empty_targets(self):
        """Test with empty targets list."""
        config = CloudsmithConfig(
            targets=[]
        )
        assert len(config.targets) == 0

    def test_missing_required_field(self):
        """Test that missing required fields raise validation error."""
        with pytest.raises(ValidationError):
            CloudsmithConfig()  # Missing targets

    def test_get_parsed_targets(self):
        """Test parsing all targets into CloudsmithTarget objects."""
        config = CloudsmithConfig(
            targets=["ubuntu/jammy", "ubuntu/noble", "el/9"]
        )
        parsed = config.get_parsed_targets()
        assert len(parsed) == 3
        assert all(isinstance(t, CloudsmithTarget) for t in parsed)
        assert parsed[0].family == "ubuntu"
        assert parsed[0].version == "jammy"
        assert parsed[2].family == "el"
        assert parsed[2].version == "9"


class TestFileConfig:
    """Test FileConfig model."""

    def test_valid_basic(self):
        """Test file config with basic fields."""
        config = FileConfig(
            s3_type="server",
            platform="jammy",
            arch="amd64",
            package_name="rstudio-server",
            filename_template="rstudio-server-{version}-amd64.deb"
        )
        assert config.s3_type == "server"
        assert config.platform == "jammy"
        assert config.arch == "amd64"
        assert config.package_name == "rstudio-server"
        assert config.version_type == "oss"
        assert config.file_type == "deb"
        assert config.cloudsmith is None

    def test_valid_with_cloudsmith(self):
        """Test file config with cloudsmith."""
        config = FileConfig(
            s3_type="server",
            platform="jammy",
            arch="amd64",
            package_name="rstudio-server",
            filename_template="rstudio-server-{version}-amd64.deb",
            cloudsmith=CloudsmithConfig(
                targets=["ubuntu/jammy", "ubuntu/noble"]
            )
        )
        assert config.cloudsmith is not None
        assert config.cloudsmith_namespace == "open"
        # Verify targets can be parsed
        parsed_targets = config.cloudsmith.get_parsed_targets()
        assert len(parsed_targets) == 2
        assert parsed_targets[0].family == "ubuntu"
        assert parsed_targets[0].version == "jammy"

    def test_null_arch(self):
        """Test file config with null arch (Windows/macOS files)."""
        config = FileConfig(
            s3_type="electron",
            platform="windows",
            arch=None,
            package_name="rstudio",
            filename_template="RStudio-{version}.exe"
        )
        assert config.arch is None
        assert config.platform == "windows"

    def test_pro_version_type(self):
        """Test file config with pro version type."""
        config = FileConfig(
            s3_type="server",
            platform="jammy",
            arch="amd64",
            package_name="rstudio-workbench",
            filename_template="rstudio-workbench-{version}-amd64.deb"
        )
        assert config.version_type == "pro"
        assert config.package_name == "rstudio-workbench"

    def test_selinux_with_custom_path(self):
        """Test SELinux file with custom destination path prefix."""
        config = FileConfig(
            s3_type="selinux",
            platform="jammy",
            arch="all",
            package_name="rstudio-workbench-selinux",
            filename_template="rstudio-workbench-selinux-jammy-{version}-all.deb",
            destination_path_prefix="server"
        )
        assert config.s3_type == "selinux"
        assert config.destination_path_prefix == "server"
        assert config.destination_bucket == "rstudio-server"  # selinux uses SERVER_S3_TYPES

    def test_missing_required_fields(self):
        """Test that missing required fields raise validation error."""
        with pytest.raises(ValidationError):
            FileConfig(
                s3_type="server",
                platform="jammy"
                # Missing many required fields
            )

    # Tests for derived properties
    def test_version_type_derived_oss(self):
        """Test that OSS packages get version_type='oss'."""
        for package_name in ["rstudio", "rstudio-server", "rstudio-server-rhel"]:
            config = FileConfig(
                s3_type="server",
                platform="jammy",
                arch="amd64",
                package_name=package_name,
                filename_template=f"{package_name}-{{version}}-amd64.deb"
            )
            assert config.version_type == "oss"
            assert config.is_oss is True
            assert config.is_pro is False

    def test_version_type_derived_pro(self):
        """Test that Pro packages get version_type='pro'."""
        for package_name in ["rstudio-pro", "rstudio-workbench", "rsp-session", "rstudio-workbench-selinux"]:
            config = FileConfig(
                s3_type="server",
                platform="jammy",
                arch="amd64",
                package_name=package_name,
                filename_template=f"{package_name}-{{version}}-amd64.deb"
            )
            assert config.version_type == "pro"
            assert config.is_oss is False
            assert config.is_pro is True

    def test_file_type_derived_deb(self):
        """Test derivation of .deb file type."""
        config = FileConfig(
            s3_type="server",
            platform="jammy",
            arch="amd64",
            package_name="rstudio-server",
            filename_template="rstudio-server-{version}-amd64.deb"
        )
        assert config.file_type == "deb"

    def test_file_type_derived_rpm(self):
        """Test derivation of .rpm file type."""
        config = FileConfig(
            s3_type="server",
            platform="rhel9",
            arch="x86_64",
            package_name="rstudio-server-rhel",
            filename_template="rstudio-server-rhel-{version}-x86_64.rpm"
        )
        assert config.file_type == "rpm"

    def test_file_type_derived_tarball(self):
        """Test derivation of .tar.gz file type."""
        config = FileConfig(
            s3_type="session",
            platform="jammy",
            arch="amd64",
            package_name="rsp-session",
            filename_template="rsp-session-jammy-{version}-amd64.tar.gz"
        )
        assert config.file_type == "tar.gz"

    def test_file_type_derived_exe(self):
        """Test derivation of .exe file type."""
        config = FileConfig(
            s3_type="electron",
            platform="windows",
            arch=None,
            package_name="rstudio",
            filename_template="RStudio-{version}.exe"
        )
        assert config.file_type == "exe"

    def test_file_type_derived_dmg(self):
        """Test derivation of .dmg file type."""
        config = FileConfig(
            s3_type="electron",
            platform="macos",
            arch=None,
            package_name="rstudio",
            filename_template="RStudio-{version}.dmg"
        )
        assert config.file_type == "dmg"

    def test_file_type_derived_zip(self):
        """Test derivation of .zip file type."""
        config = FileConfig(
            s3_type="electron",
            platform="windows",
            arch=None,
            package_name="rstudio",
            filename_template="RStudio-{version}.zip"
        )
        assert config.file_type == "zip"

    def test_file_type_invalid_extension(self):
        """Test that invalid extensions raise ValueError."""
        config = FileConfig(
            s3_type="server",
            platform="jammy",
            arch="amd64",
            package_name="rstudio-server",
            filename_template="rstudio-server-{version}.unknown"
        )
        with pytest.raises(ValueError, match="Cannot derive file_type"):
            _ = config.file_type

    def test_destination_bucket_desktop(self):
        """Test that electron s3_type derives rstudio-desktop bucket."""
        config = FileConfig(
            s3_type="electron",
            platform="jammy",
            arch="amd64",
            package_name="rstudio",
            filename_template="rstudio-{version}-amd64.deb"
        )
        assert config.destination_bucket == "rstudio-desktop"

    def test_destination_bucket_server(self):
        """Test that server s3_type derives rstudio-server bucket."""
        config = FileConfig(
            s3_type="server",
            platform="jammy",
            arch="amd64",
            package_name="rstudio-server",
            filename_template="rstudio-server-{version}-amd64.deb"
        )
        assert config.destination_bucket == "rstudio-server"

    def test_destination_bucket_session(self):
        """Test that session s3_type derives rstudio-desktop bucket."""
        config = FileConfig(
            s3_type="session",
            platform="jammy",
            arch="amd64",
            package_name="rsp-session",
            filename_template="rsp-session-jammy-{version}-amd64.tar.gz"
        )
        assert config.destination_bucket == "rstudio-desktop"

    def test_destination_bucket_selinux(self):
        """Test that selinux s3_type derives rstudio-server bucket."""
        config = FileConfig(
            s3_type="selinux",
            platform="jammy",
            arch="all",
            package_name="rstudio-workbench-selinux",
            filename_template="rstudio-workbench-selinux-{version}.deb",
            destination_path_prefix="server"
        )
        assert config.destination_bucket == "rstudio-server"

    def test_cloudsmith_namespace_oss(self):
        """Test that OSS packages get cloudsmith namespace 'open'."""
        config = FileConfig(
            s3_type="electron",
            platform="jammy",
            arch="amd64",
            package_name="rstudio",
            filename_template="rstudio-{version}-amd64.deb",
            cloudsmith=CloudsmithConfig(targets=["jammy", "noble"])
        )
        assert config.cloudsmith_namespace == "open"

    def test_cloudsmith_namespace_pro(self):
        """Test that Pro packages get cloudsmith namespace 'pro'."""
        config = FileConfig(
            s3_type="server",
            platform="jammy",
            arch="amd64",
            package_name="rstudio-workbench",
            filename_template="rstudio-workbench-{version}-amd64.deb",
            cloudsmith=CloudsmithConfig(targets=["ubuntu/jammy"])
        )
        assert config.cloudsmith_namespace == "pro"

    def test_cloudsmith_target_parsing(self):
        """Test that cloudsmith targets can be parsed correctly."""
        config = FileConfig(
            s3_type="electron",
            platform="jammy",
            arch="amd64",
            package_name="rstudio",
            filename_template="rstudio-{version}-amd64.deb",
            cloudsmith=CloudsmithConfig(targets=["ubuntu/jammy", "ubuntu/noble", "debian/bookworm"])
        )
        parsed_targets = config.cloudsmith.get_parsed_targets()
        assert len(parsed_targets) == 3
        assert parsed_targets[0].family == "ubuntu"
        assert parsed_targets[0].version == "jammy"
        assert parsed_targets[2].family == "debian"
        assert parsed_targets[2].version == "bookworm"

    def test_cloudsmith_properties_none_without_cloudsmith(self):
        """Test that cloudsmith properties return None when cloudsmith is not configured."""
        config = FileConfig(
            s3_type="electron",
            platform="windows",
            arch=None,
            package_name="rstudio",
            filename_template="RStudio-{version}.exe"
        )
        assert config.cloudsmith_namespace is None


class TestBinariesConfig:
    """Test BinariesConfig model."""

    def test_valid_minimal(self):
        """Test with minimal valid configuration."""
        config = BinariesConfig(
            s3_source_bucket="rstudio-ide-build",
            s3_server_release_bucket="rstudio-server",
            s3_desktop_release_bucket="rstudio-desktop",
            s3_debug_source_bucket="rstudio-debug-symbols",
            s3_debug_dest_bucket="rstudio-dbginfo",
            files=[]
        )
        assert config.s3_source_bucket == "rstudio-ide-build"
        assert len(config.files) == 0
        assert config.cloudsmith_org is None

    def test_valid_with_files(self):
        """Test with files list."""
        config = BinariesConfig(
            s3_source_bucket="rstudio-ide-build",
            s3_server_release_bucket="rstudio-server",
            s3_desktop_release_bucket="rstudio-desktop",
            s3_debug_source_bucket="rstudio-debug-symbols",
            s3_debug_dest_bucket="rstudio-dbginfo",
            files=[
                FileConfig(
                    s3_type="server",
                    platform="jammy",
                    arch="amd64",
                    package_name="rstudio-server",
                    filename_template="rstudio-server-{version}-amd64.deb"
                )
            ]
        )
        assert len(config.files) == 1
        assert config.files[0].package_name == "rstudio-server"

    def test_valid_with_cloudsmith_org(self):
        """Test with optional cloudsmith_org."""
        config = BinariesConfig(
            s3_source_bucket="rstudio-ide-build",
            s3_server_release_bucket="rstudio-server",
            s3_desktop_release_bucket="rstudio-desktop",
            s3_debug_source_bucket="rstudio-debug-symbols",
            s3_debug_dest_bucket="rstudio-dbginfo",
            cloudsmith_org="posit",
            files=[]
        )
        assert config.cloudsmith_org == "posit"

    def test_multiple_files(self):
        """Test with multiple files."""
        config = BinariesConfig(
            s3_source_bucket="rstudio-ide-build",
            s3_server_release_bucket="rstudio-server",
            s3_desktop_release_bucket="rstudio-desktop",
            s3_debug_source_bucket="rstudio-debug-symbols",
            s3_debug_dest_bucket="rstudio-dbginfo",
            files=[
                FileConfig(
                    s3_type="server",
                    platform="jammy",
                    arch="amd64",
                    package_name="rstudio-server",
                    filename_template="rstudio-server-{version}-amd64.deb"
                ),
                FileConfig(
                    s3_type="electron",
                    platform="windows",
                    arch=None,
                    package_name="rstudio",
                    filename_template="RStudio-{version}.exe"
                )
            ]
        )
        assert len(config.files) == 2
        assert config.files[0].platform == "jammy"
        assert config.files[1].platform == "windows"

    def test_missing_required_field(self):
        """Test that missing required fields raise validation error."""
        with pytest.raises(ValidationError):
            BinariesConfig(
                s3_source_bucket="rstudio-ide-build"
                # Missing many required fields
            )


class TestHelperFunctions:
    """Test helper functions for loading configurations."""

    def test_get_config_path(self):
        """Test getting config path for a branch."""
        path = get_config_path("globemaster-allium")
        assert path.name == "globemaster-allium.json"
        assert path.parent.name == "data"

    def test_load_binaries_config(self, tmp_path):
        """Test loading a valid config file."""
        config_file = tmp_path / "test-config.json"
        config_data = {
            "s3_source_bucket": "rstudio-ide-build",
            "s3_server_release_bucket": "rstudio-server",
            "s3_desktop_release_bucket": "rstudio-desktop",
            "s3_debug_source_bucket": "rstudio-debug-symbols",
            "s3_debug_dest_bucket": "rstudio-dbginfo",
            "files": [
                {
                    "s3_type": "server",
                    "platform": "jammy",
                    "arch": "amd64",
                    "package_name": "rstudio-server",
                    "filename_template": "rstudio-server-{version}-amd64.deb"
                }
            ]
        }

        with open(config_file, 'w') as f:
            json.dump(config_data, f)

        config = load_binaries_config(config_file)
        assert config.s3_source_bucket == "rstudio-ide-build"
        assert len(config.files) == 1

    def test_load_binaries_config_not_found(self):
        """Test loading a nonexistent config file."""
        with pytest.raises(FileNotFoundError):
            load_binaries_config(Path("/nonexistent/config.json"))

    def test_load_binaries_config_invalid_json(self, tmp_path):
        """Test loading a malformed JSON file."""
        config_file = tmp_path / "invalid.json"
        with open(config_file, 'w') as f:
            f.write("{ invalid json }")

        with pytest.raises(json.JSONDecodeError):
            load_binaries_config(config_file)

    def test_load_binaries_config_invalid_structure(self, tmp_path):
        """Test loading JSON with invalid structure."""
        config_file = tmp_path / "invalid-structure.json"
        config_data = {
            "s3_source_bucket": "rstudio-ide-build"
            # Missing required fields
        }

        with open(config_file, 'w') as f:
            json.dump(config_data, f)

        with pytest.raises(ValidationError):
            load_binaries_config(config_file)

    def test_load_binaries_config_for_branch(self):
        """Test loading config by branch name (if file exists)."""
        # This will only pass if globemaster-allium.json exists in the binaries directory
        try:
            config = load_binaries_config_for_branch("globemaster-allium")
            assert isinstance(config, BinariesConfig)
            assert config.s3_source_bucket == "rstudio-ide-build"
        except FileNotFoundError:
            # If the file doesn't exist yet, that's okay for this test
            pytest.skip("globemaster-allium.json not found")

    def test_load_binaries_config_for_branch_not_found(self):
        """Test loading config for nonexistent branch."""
        with pytest.raises(FileNotFoundError):
            load_binaries_config_for_branch("nonexistent-branch")

    def test_all_data_files_parse_correctly(self):
        """Test that all JSON files in the data directory parse correctly."""
        data_dir = Path(__file__).parent / "data"

        # Skip if data directory doesn't exist
        if not data_dir.exists():
            pytest.skip("data directory not found")

        # Find all JSON files in the data directory
        json_files = list(data_dir.glob("*.json"))

        # Skip if no JSON files found
        if not json_files:
            pytest.skip("no JSON files found in data directory")

        # Track failures for detailed reporting
        failures = []

        # Try to load each JSON file
        for json_file in json_files:
            try:
                config = load_binaries_config(json_file)
                assert isinstance(config, BinariesConfig), f"{json_file.name}: loaded config is not a BinariesConfig instance"
                # Basic validation - ensure required fields are present
                assert config.s3_source_bucket, f"{json_file.name}: s3_source_bucket is empty"
                assert config.files is not None, f"{json_file.name}: files list is None"
            except Exception as e:
                failures.append(f"{json_file.name}: {type(e).__name__}: {str(e)}")

        # Report all failures at once
        if failures:
            pytest.fail(f"Failed to parse {len(failures)} config file(s):\n" + "\n".join(failures))
