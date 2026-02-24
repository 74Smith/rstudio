#!/usr/bin/env python3
"""
Unit tests for cloudsmith_upload.py

These tests validate the functionality without hardcoding specific versions
or testing exact configuration contents.
"""

import asyncio
import json
import pytest
from pathlib import Path
from unittest.mock import AsyncMock, MagicMock, patch
from pydantic import ValidationError

import sys

# Import version utilities and shared config models
sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from version_utils import parse_pro_version, parse_os_version
from binaries.binaries_config import (
    BinariesConfig,
    FileConfig,
    CloudsmithConfig,
    CloudsmithTarget,
    load_binaries_config,
    load_binaries_config_for_branch,
)

from cloudsmith_upload import (
    UploadContext,
    get_upload_contexts,
    download_binary_async,
    upload_to_cloudsmith_async,
    process_upload_context_async,
    process_all_uploads,
    check_cloudsmith_package_exists,
    verify_cloudsmith_packages,
)


class TestUploadContext:
    """Test UploadContext fields and properties."""

    def test_package_name(self):
        """Test that package name is accessible."""
        file_config = FileConfig(
            product_type="server",
            platform="jammy",
            arch="amd64",
            package_name="rstudio-server",
            filename_template="rstudio-server-{version}-amd64.deb",
            cloudsmith=CloudsmithConfig(targets=["ubuntu/jammy"])
        )
        target = CloudsmithTarget.parse_target("ubuntu/jammy")
        ctx = UploadContext(
            file_config=file_config,
            file_version="2026.01.0-392",
            cloudsmith_version="2026.01.0+392",
            cloudsmith_org="posit",
            target=target
        )
        assert ctx.file_config.package_name == "rstudio-server"

    def test_cloudsmith_version(self):
        """Test that cloudsmith version is stored correctly."""
        file_config = FileConfig(
            product_type="server",
            platform="jammy",
            arch="amd64",
            package_name="rstudio-server",
            filename_template="rstudio-server-{version}-amd64.deb",
            cloudsmith=CloudsmithConfig(targets=["ubuntu/jammy"])
        )
        ctx = UploadContext(
            file_config=file_config,
            file_version="2026.01.0-392",
            cloudsmith_version="2026.01.0+392",
            cloudsmith_org="posit",
            target=CloudsmithTarget.parse_target("ubuntu/jammy")
        )
        assert ctx.cloudsmith_version == "2026.01.0+392"

    def test_owner_repo_property(self):
        """Test that owner_repo can be constructed."""
        file_config = FileConfig(
            product_type="server",
            platform="jammy",
            arch="amd64",
            package_name="rstudio-server",
            filename_template="rstudio-server-{version}-amd64.deb",
            cloudsmith=CloudsmithConfig(targets=["jammy"])
        )
        ctx = UploadContext(
            file_config=file_config,
            file_version="2026.01.0-392",
            cloudsmith_version="2026.01.0+392",
            cloudsmith_org="posit",
            target=CloudsmithTarget.parse_target("ubuntu/jammy")
        )
        owner_repo = f"{ctx.cloudsmith_org}/{ctx.file_config.cloudsmith_namespace}"
        assert owner_repo == "posit/open"


class TestSharedConfigModels:
    """Test that shared configuration models validate correctly."""

    def test_file_config_with_cloudsmith(self):
        """Test FileConfig with cloudsmith configuration."""
        file_config = FileConfig(
            product_type="server",
            platform="jammy",
            arch="amd64",
            package_name="rstudio-server",
            filename_template="rstudio-server-{version}-amd64.deb",
            cloudsmith=CloudsmithConfig(
                targets=["ubuntu/jammy", "ubuntu/noble"]
            )
        )
        assert file_config.package_name == "rstudio-server"
        assert file_config.cloudsmith is not None
        assert len(file_config.cloudsmith.targets) == 2

    def test_file_config_without_cloudsmith(self):
        """Test FileConfig without cloudsmith (stable release only)."""
        file_config = FileConfig(
            product_type="electron",
            platform="windows",
            arch=None,
            package_name="rstudio",
            filename_template="RStudio-{version}.exe"
        )
        assert file_config.package_name == "rstudio"
        assert file_config.cloudsmith is None

    def test_file_config_is_oss_property(self):
        """Test is_oss property."""
        file_config = FileConfig(
            product_type="server",
            platform="jammy",
            arch="amd64",
            package_name="rstudio-server",
            filename_template="rstudio-server-{version}-amd64.deb"
        )
        assert file_config.is_oss is True
        assert file_config.is_pro is False

    def test_file_config_is_pro_property(self):
        """Test is_pro property."""
        file_config = FileConfig(
            product_type="server",
            platform="jammy",
            arch="amd64",
            package_name="rstudio-workbench",
            filename_template="rstudio-workbench-{version}-amd64.deb"
        )
        assert file_config.is_pro is True
        assert file_config.is_oss is False

    def test_binaries_config_model_valid(self):
        """Test BinariesConfig model with unified structure."""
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
                    filename_template="rstudio-server-{version}-amd64.deb",
                    cloudsmith=CloudsmithConfig(
                        targets=["ubuntu/jammy"]
                    )
                )
            ]
        )
        assert config.cloudsmith_org == "posit"
        assert len(config.files) == 1
        assert config.files[0].package_name == "rstudio-server"


class TestUploadContextProperties:
    """Test UploadContext computed properties."""

    def test_filename_property(self):
        """Test that filename property returns correct value."""
        file_config = FileConfig(
            product_type="electron",
            platform="jammy",
            arch="amd64",
            package_name="rstudio",
            filename_template="rstudio-{version}-amd64.deb",
            cloudsmith=CloudsmithConfig(targets=["ubuntu/jammy"])
        )
        task = UploadContext(
            file_config=file_config,
            file_version="2026.01.0-392",
            cloudsmith_version="2026.01.0+392",
            cloudsmith_org="posit",
            target=CloudsmithTarget.parse_target("ubuntu/jammy")
        )
        assert task.filename == "rstudio-2026.01.0-392-amd64.deb"

    def test_package_type_deb(self):
        """Test package type for .deb files."""
        file_config = FileConfig(
            product_type="server",
            platform="jammy",
            arch="amd64",
            package_name="rstudio-server",
            filename_template="rstudio-server-{version}-amd64.deb",
            cloudsmith=CloudsmithConfig(targets=["ubuntu/jammy"])
        )
        task = UploadContext(
            file_config=file_config,
            file_version="2026.01.0-392",
            cloudsmith_version="2026.01.0+392",
            cloudsmith_org="posit",
            target=CloudsmithTarget.parse_target("ubuntu/jammy")
        )
        assert task.file_config.file_type == "deb"

    def test_package_type_rpm(self):
        """Test package type for .rpm files."""
        file_config = FileConfig(
            product_type="server",
            platform="rhel9",
            arch="x86_64",
            package_name="rstudio-server-rhel",
            filename_template="rstudio-server-rhel-{version}-x86_64.rpm",
            cloudsmith=CloudsmithConfig(targets=["el/9"])
        )
        task = UploadContext(
            file_config=file_config,
            file_version="2026.01.0-392",
            cloudsmith_version="2026.01.0+392",
            cloudsmith_org="posit",
            target=CloudsmithTarget.parse_target("el/9")
        )
        assert task.file_config.file_type == "rpm"

    def test_s3_path_property(self):
        """Test that s3_path property constructs correct path."""
        file_config = FileConfig(
            product_type="server",
            platform="jammy",
            arch="amd64",
            package_name="rstudio-server",
            filename_template="rstudio-server-{version}-amd64.deb",
            cloudsmith=CloudsmithConfig(targets=["ubuntu/jammy"])
        )
        task = UploadContext(
            file_config=file_config,
            file_version="2026.01.0-392",
            cloudsmith_version="2026.01.0+392",
            cloudsmith_org="posit",
            target=CloudsmithTarget.parse_target("ubuntu/jammy")
        )
        assert task.s3_source_path == "server/jammy/amd64/rstudio-server-2026.01.0-392-amd64.deb"


class TestLoadBinariesConfig:
    """Test loading and validating binaries configuration files."""

    def test_load_valid_config(self, tmp_path):
        """Test loading a valid unified configuration file."""
        config_data = {
            "s3_source_bucket": "rstudio-ide-build",
            "s3_server_release_bucket": "rstudio-server",
            "s3_desktop_release_bucket": "rstudio-desktop",
            "s3_debug_source_bucket": "rstudio-debug-symbols",
            "s3_debug_dest_bucket": "rstudio-dbginfo",
            "cloudsmith_org": "test-org",
            "files": [
                {
                    "product_type": "server",
                    "platform": "jammy",
                    "arch": "amd64",
                    "package_name": "test-package",
                    "version_type": "oss",
                    "file_type": "deb",
                    "filename_template": "test-package-{version}-amd64.deb",
                    "stable_release": {
                        "destination_bucket": "rstudio-server"
                    },
                    "cloudsmith": {
                        "targets": ["ubuntu/jammy"]
                    }
                }
            ]
        }

        config_file = tmp_path / "test_config.json"
        with open(config_file, "w") as f:
            json.dump(config_data, f)

        config = load_binaries_config(config_file)
        assert isinstance(config, BinariesConfig)
        assert config.cloudsmith_org == "test-org"
        assert len(config.files) == 1
        assert config.files[0].package_name == "test-package"

    def test_load_invalid_json(self, tmp_path):
        """Test that malformed JSON raises error."""
        config_file = tmp_path / "bad_config.json"
        with open(config_file, "w") as f:
            f.write("{ invalid json }")

        with pytest.raises(json.JSONDecodeError):
            load_binaries_config(config_file)

    def test_load_missing_file(self):
        """Test that missing file raises FileNotFoundError."""
        with pytest.raises(FileNotFoundError):
            load_binaries_config(Path("/nonexistent/config.json"))

    def test_load_invalid_schema(self, tmp_path):
        """Test that invalid schema raises ValidationError."""
        config_data = {
            "cloudsmith_org": "test-org",
            # Missing required bucket fields and 'files' list
        }

        config_file = tmp_path / "invalid_schema.json"
        with open(config_file, "w") as f:
            json.dump(config_data, f)

        with pytest.raises(ValidationError):
            load_binaries_config(config_file)


class TestGetUploadContexts:
    """Test upload task generation."""

    def test_get_upload_contexts_basic(self, tmp_path, monkeypatch):
        """Test basic binary config generation."""
        config_data = {
            "s3_source_bucket": "rstudio-ide-build",
            "s3_server_release_bucket": "rstudio-server",
            "s3_desktop_release_bucket": "rstudio-desktop",
            "s3_debug_source_bucket": "rstudio-debug-symbols",
            "s3_debug_dest_bucket": "rstudio-dbginfo",
            "cloudsmith_org": "test-org",
            "files": [
                {
                    "product_type": "electron",
                    "platform": "jammy",
                    "arch": "amd64",
                    "package_name": "rstudio",
                    "version_type": "oss",
                    "file_type": "deb",
                    "filename_template": "rstudio-{version}-amd64.deb",
                    "stable_release": {
                        "destination_bucket": "rstudio-desktop"
                    },
                    "cloudsmith": {
                        "targets": ["ubuntu/jammy", "ubuntu/noble"]
                    }
                }
            ]
        }

        config_file = tmp_path / "test.json"
        with open(config_file, "w") as f:
            json.dump(config_data, f)

        # Mock get_config_path to return our test file
        import binaries.binaries_config
        monkeypatch.setattr(binaries.binaries_config, "get_config_path", lambda branch: config_file)

        os_version = parse_os_version("2026.01.0+392")
        pro_version = parse_pro_version("2026.01.0+392.pro5")

        tasks = get_upload_contexts(
            os_version=os_version,
            pro_version=pro_version,
            current_release_branch="test"
        )

        # Should generate 2 tasks (one for each cloudsmith target)
        assert len(tasks) == 2
        assert all(isinstance(c, UploadContext) for c in tasks)

        # Check that paths are constructed correctly
        assert all("electron/jammy/amd64" in c.s3_source_path for c in tasks)
        assert all("rstudio-2026.01.0-392-amd64.deb" in c.s3_source_path for c in tasks)

        # Check cloudsmith repos
        repos = [c.cloudsmith_repo for c in tasks]
        assert "test-org/open/ubuntu/jammy" in repos
        assert "test-org/open/ubuntu/noble" in repos

    def test_get_upload_contexts_uses_pro_version(self, tmp_path, monkeypatch):
        """Test that pro version is used when version_type is 'pro'."""
        config_data = {
            "s3_source_bucket": "rstudio-ide-build",
            "s3_server_release_bucket": "rstudio-server",
            "s3_desktop_release_bucket": "rstudio-desktop",
            "s3_debug_source_bucket": "rstudio-debug-symbols",
            "s3_debug_dest_bucket": "rstudio-dbginfo",
            "cloudsmith_org": "test-org",
            "files": [
                {
                    "product_type": "server",
                    "platform": "jammy",
                    "arch": "amd64",
                    "package_name": "rstudio-workbench",
                    "version_type": "pro",
                    "file_type": "deb",
                    "filename_template": "rstudio-workbench-{version}-amd64.deb",
                    "stable_release": {
                        "destination_bucket": "rstudio-server"
                    },
                    "cloudsmith": {
                        "targets": ["ubuntu/jammy"]
                    }
                }
            ]
        }

        config_file = tmp_path / "test.json"
        with open(config_file, "w") as f:
            json.dump(config_data, f)

        import binaries.binaries_config
        monkeypatch.setattr(binaries.binaries_config, "get_config_path", lambda branch: config_file)

        os_version = parse_os_version("2026.01.0+392")
        pro_version = parse_pro_version("2026.01.0+392.pro5")

        tasks = get_upload_contexts(
            os_version=os_version,
            pro_version=pro_version,
            current_release_branch="test"
        )

        assert len(tasks) == 1
        # Should use pro_version in filename
        assert "rstudio-workbench-2026.01.0-392.pro5-amd64.deb" in tasks[0].s3_source_path

    def test_get_upload_contexts_skips_files_without_cloudsmith(self, tmp_path, monkeypatch):
        """Test that files without cloudsmith config are skipped."""
        config_data = {
            "s3_source_bucket": "rstudio-ide-build",
            "s3_server_release_bucket": "rstudio-server",
            "s3_desktop_release_bucket": "rstudio-desktop",
            "s3_debug_source_bucket": "rstudio-debug-symbols",
            "s3_debug_dest_bucket": "rstudio-dbginfo",
            "cloudsmith_org": "test-org",
            "files": [
                {
                    "product_type": "electron",
                    "platform": "windows",
                    "arch": None,
                    "package_name": "rstudio",
                    "version_type": "oss",
                    "file_type": "exe",
                    "filename_template": "RStudio-{version}.exe",
                    "stable_release": {
                        "destination_bucket": "rstudio-desktop"
                    }
                }
            ]
        }

        config_file = tmp_path / "test.json"
        with open(config_file, "w") as f:
            json.dump(config_data, f)

        import binaries.binaries_config
        monkeypatch.setattr(binaries.binaries_config, "get_config_path", lambda branch: config_file)

        os_version = parse_os_version("2026.01.0+392")
        pro_version = parse_pro_version("2026.01.0+392.pro5")

        tasks = get_upload_contexts(
            os_version=os_version,
            pro_version=pro_version,
            current_release_branch="test"
        )

        # Should be empty since no files have cloudsmith config
        assert len(tasks) == 0

    def test_get_upload_contexts_rpm_extension(self, tmp_path, monkeypatch):
        """Test that x86_64 architecture generates .rpm files."""
        config_data = {
            "s3_source_bucket": "rstudio-ide-build",
            "s3_server_release_bucket": "rstudio-server",
            "s3_desktop_release_bucket": "rstudio-desktop",
            "s3_debug_source_bucket": "rstudio-debug-symbols",
            "s3_debug_dest_bucket": "rstudio-dbginfo",
            "cloudsmith_org": "test-org",
            "files": [
                {
                    "product_type": "server",
                    "platform": "rhel9",
                    "arch": "x86_64",
                    "package_name": "rstudio-server-rhel",
                    "version_type": "oss",
                    "file_type": "rpm",
                    "filename_template": "rstudio-server-rhel-{version}-x86_64.rpm",
                    "stable_release": {
                        "destination_bucket": "rstudio-server"
                    },
                    "cloudsmith": {
                        "targets": ["el/9"]
                    }
                }
            ]
        }

        config_file = tmp_path / "test.json"
        with open(config_file, "w") as f:
            json.dump(config_data, f)

        import binaries.binaries_config
        monkeypatch.setattr(binaries.binaries_config, "get_config_path", lambda branch: config_file)

        os_version = parse_os_version("2026.01.0+392")
        pro_version = parse_pro_version("2026.01.0+392.pro5")

        tasks = get_upload_contexts(
            os_version=os_version,
            pro_version=pro_version,
            current_release_branch="test"
        )

        assert len(tasks) == 1
        assert tasks[0].filename.endswith(".rpm")
        assert "x86_64" in tasks[0].s3_source_path


class TestCloudsmithChecking:
    """Test Cloudsmith package existence checking functionality."""

    def create_test_upload_task(self, arch="amd64", platform="jammy", file_type="deb", family="ubuntu", version="jammy"):
        """Helper to create test UploadContext for checking tests."""
        target_string = f"{family}/{version}"
        file_config = FileConfig(
            product_type="server",
            platform=platform,
            arch=arch,
            package_name="rstudio-server",
            filename_template=f"rstudio-server-{{version}}-{arch}.{file_type}",
            cloudsmith=CloudsmithConfig(targets=[target_string])
        )
        return UploadContext(
            file_config=file_config,
            file_version="2026.01.0-392",
            cloudsmith_version="2026.01.0+392",
            cloudsmith_org="posit",
            target=CloudsmithTarget.parse_target(target_string)
        )

    @pytest.mark.asyncio
    async def test_check_cloudsmith_package_exists_deb(self):
        """Test checking if a DEB package exists in Cloudsmith."""
        task = self.create_test_upload_task()

        with patch('cloudsmith_upload.asyncio.create_subprocess_exec') as mock_exec:
            mock_process = AsyncMock()
            # Include distro_version field to match the target distribution
            mock_process.communicate.return_value = (
                b'[{"name": "rstudio-server", "version": "2026.01.0+392", "distro_version": "ubuntu/jammy"}]',
                b''
            )
            mock_process.returncode = 0
            mock_exec.return_value = mock_process

            exists, filename, repo = await check_cloudsmith_package_exists(task)

            assert exists is True
            assert filename == "rstudio-server-2026.01.0-392-amd64.deb"
            assert repo == "posit/open/ubuntu/jammy"

            # Verify that the command uses owner_repo property
            mock_exec.assert_called_once()
            call_args = mock_exec.call_args[0]
            # Command is: cloudsmith list packages posit/open --query ...
            assert call_args[3] == "posit/open"  # Should be just OWNER/REPO, not posit/open/ubuntu/jammy

    @pytest.mark.asyncio
    async def test_check_cloudsmith_package_not_exists(self):
        """Test checking when package doesn't exist in Cloudsmith (old list format)."""
        task = self.create_test_upload_task()

        with patch('cloudsmith_upload.asyncio.create_subprocess_exec') as mock_exec:
            mock_process = AsyncMock()
            mock_process.communicate.return_value = (b'[]', b'')
            mock_process.returncode = 0
            mock_exec.return_value = mock_process

            exists, filename, repo = await check_cloudsmith_package_exists(task)

            assert exists is False
            assert filename == "rstudio-server-2026.01.0-392-amd64.deb"
            assert repo == "posit/open/ubuntu/jammy"

    @pytest.mark.asyncio
    async def test_check_cloudsmith_package_not_exists_new_format(self):
        """Test checking when package doesn't exist in Cloudsmith (new dict format)."""
        task = self.create_test_upload_task()

        with patch('cloudsmith_upload.asyncio.create_subprocess_exec') as mock_exec:
            mock_process = AsyncMock()
            # New format: dict with 'data' field and metadata
            response = {
                'data': [],
                'meta': {
                    'pagination': {
                        'page': 1,
                        'page_max': 1,
                        'page_results_from': 0,
                        'page_results_len': 0,
                        'page_results_to': 0,
                        'page_size': 30,
                        'results_total': 0
                    }
                }
            }
            mock_process.communicate.return_value = (json.dumps(response).encode(), b'')
            mock_process.returncode = 0
            mock_exec.return_value = mock_process

            exists, filename, repo = await check_cloudsmith_package_exists(task)

            assert exists is False
            assert filename == "rstudio-server-2026.01.0-392-amd64.deb"
            assert repo == "posit/open/ubuntu/jammy"

    @pytest.mark.asyncio
    async def test_check_cloudsmith_package_exists_new_format(self):
        """Test checking when package exists in Cloudsmith (new dict format)."""
        task = self.create_test_upload_task()

        with patch('cloudsmith_upload.asyncio.create_subprocess_exec') as mock_exec:
            mock_process = AsyncMock()
            # New format: dict with 'data' field containing packages
            response = {
                'data': [
                    {
                        'name': 'rstudio-server',
                        'version': '2026.01.0+392',
                        'distro_version': 'ubuntu/jammy'
                    }
                ],
                'meta': {
                    'pagination': {
                        'page': 1,
                        'page_max': 1,
                        'page_results_from': 1,
                        'page_results_len': 1,
                        'page_results_to': 1,
                        'page_size': 30,
                        'results_total': 1
                    }
                }
            }
            mock_process.communicate.return_value = (json.dumps(response).encode(), b'')
            mock_process.returncode = 0
            mock_exec.return_value = mock_process

            exists, filename, repo = await check_cloudsmith_package_exists(task)

            assert exists is True
            assert filename == "rstudio-server-2026.01.0-392-amd64.deb"
            assert repo == "posit/open/ubuntu/jammy"

    @pytest.mark.asyncio
    async def test_check_cloudsmith_package_exists_wrong_distro(self):
        """Test checking when package exists but in a different distribution (false positive bug)."""
        # Create task for ubuntu/noble
        task = self.create_test_upload_task(platform="noble", family="ubuntu", version="noble")

        with patch('cloudsmith_upload.asyncio.create_subprocess_exec') as mock_exec:
            mock_process = AsyncMock()
            # Package exists in ubuntu/jammy but we're checking for ubuntu/noble
            mock_process.communicate.return_value = (
                b'[{"name": "rstudio-server", "version": "2026.01.0+392", "distro_version": "ubuntu/jammy"}]',
                b''
            )
            mock_process.returncode = 0
            mock_exec.return_value = mock_process

            exists, filename, repo = await check_cloudsmith_package_exists(task)

            # Should return False because distro doesn't match
            assert exists is False
            assert filename == "rstudio-server-2026.01.0-392-amd64.deb"
            assert repo == "posit/open/ubuntu/noble"

    @pytest.mark.asyncio
    async def test_check_cloudsmith_package_exists_rpm(self):
        """Test checking if an RPM package exists in Cloudsmith."""
        task = self.create_test_upload_task(file_type="rpm", arch="x86_64", platform="rhel9", family="el", version="9")

        with patch('cloudsmith_upload.asyncio.create_subprocess_exec') as mock_exec:
            mock_process = AsyncMock()
            # Include distro_version field to match the target distribution
            mock_process.communicate.return_value = (
                b'[{"name": "rstudio-server", "version": "2026.01.0+392", "distro_version": "el/9"}]',
                b''
            )
            mock_process.returncode = 0
            mock_exec.return_value = mock_process

            exists, filename, repo = await check_cloudsmith_package_exists(task)

            assert exists is True
            assert filename == "rstudio-server-2026.01.0-392-x86_64.rpm"
            assert repo == "posit/open/el/9"

    @pytest.mark.asyncio
    async def test_verify_cloudsmith_packages_mixed(self):
        """Test verifying multiple packages with some existing and some not."""
        task1 = self.create_test_upload_task(platform="jammy", family="ubuntu", version="jammy")
        task2 = self.create_test_upload_task(platform="noble", family="ubuntu", version="noble")
        tasks = [task1, task2]

        with patch('cloudsmith_upload.check_cloudsmith_package_exists') as mock_check:
            # First package exists in jammy, second doesn't exist in noble
            mock_check.side_effect = [
                (True, "rstudio-server-2026.01.0-392-amd64.deb", "posit/open/ubuntu/jammy"),
                (False, "rstudio-server-2026.01.0-392-amd64.deb", "posit/open/ubuntu/noble"),
            ]

            packages_to_upload, existing_packages = await verify_cloudsmith_packages(tasks)

            assert len(packages_to_upload) == 1
            assert len(existing_packages) == 1
            assert existing_packages[0] == ("rstudio-server-2026.01.0-392-amd64.deb", "posit/open/ubuntu/jammy")
            assert packages_to_upload[0].cloudsmith_repo == "posit/open/ubuntu/noble"

    @pytest.mark.asyncio
    async def test_check_cloudsmith_package_exists_raises_on_command_failure(self):
        """Test that check raises RuntimeError when cloudsmith command fails."""
        task = self.create_test_upload_task()

        with patch('cloudsmith_upload.asyncio.create_subprocess_exec') as mock_exec:
            mock_process = AsyncMock()
            mock_process.communicate.return_value = (b'', b'Invalid credentials')
            mock_process.returncode = 1
            mock_exec.return_value = mock_process

            with pytest.raises(RuntimeError, match="Failed to check Cloudsmith"):
                await check_cloudsmith_package_exists(task)

    @pytest.mark.asyncio
    async def test_verify_cloudsmith_packages_halts_on_check_failure(self):
        """Test that verify halts when any check fails."""
        task = self.create_test_upload_task()
        tasks = [task]

        with patch('cloudsmith_upload.check_cloudsmith_package_exists') as mock_check:
            # Simulate check failure
            mock_check.side_effect = RuntimeError("Connection failed")

            with pytest.raises(RuntimeError, match="Connection failed"):
                await verify_cloudsmith_packages(tasks)


class TestAPIKeyValidation:
    """Test API key validation in main function."""

    def test_api_key_required_for_live_upload(self, tmp_path, monkeypatch):
        """Test that CLOUDSMITH_API_KEY is required for live uploads."""
        import os
        from cloudsmith_upload import main

        # Create minimal config
        config_data = {
            "s3_source_bucket": "rstudio-ide-build",
            "s3_server_release_bucket": "rstudio-server",
            "s3_desktop_release_bucket": "rstudio-desktop",
            "s3_debug_source_bucket": "rstudio-debug-symbols",
            "s3_debug_dest_bucket": "rstudio-dbginfo",
            "cloudsmith_org": "test-org",
            "files": []
        }

        config_file = tmp_path / "test.json"
        with open(config_file, "w") as f:
            json.dump(config_data, f)

        import binaries.binaries_config
        monkeypatch.setattr(binaries.binaries_config, "get_config_path", lambda branch: config_file)

        # Unset CLOUDSMITH_API_KEY
        monkeypatch.delenv("CLOUDSMITH_API_KEY", raising=False)

        # Mock sys.argv for live upload (no --dry-run)
        monkeypatch.setattr("sys.argv", [
            "cloudsmith_upload.py",
            "--os-version", "2026.01.0+392",
            "--pro-version", "2026.01.0+392.pro5",
            "--current-release-branch", "test"
        ])

        # Should fail with exit code 1
        exit_code = main()
        assert exit_code == 1

    def test_api_key_required_for_dry_run(self, tmp_path, monkeypatch):
        """Test that CLOUDSMITH_API_KEY is required even in dry-run mode."""
        import os
        from cloudsmith_upload import main

        # Create minimal config
        config_data = {
            "s3_source_bucket": "rstudio-ide-build",
            "s3_server_release_bucket": "rstudio-server",
            "s3_desktop_release_bucket": "rstudio-desktop",
            "s3_debug_source_bucket": "rstudio-debug-symbols",
            "s3_debug_dest_bucket": "rstudio-dbginfo",
            "cloudsmith_org": "test-org",
            "files": []
        }

        config_file = tmp_path / "test.json"
        with open(config_file, "w") as f:
            json.dump(config_data, f)

        import binaries.binaries_config
        monkeypatch.setattr(binaries.binaries_config, "get_config_path", lambda branch: config_file)

        # Unset CLOUDSMITH_API_KEY
        monkeypatch.delenv("CLOUDSMITH_API_KEY", raising=False)

        # Mock sys.argv for dry-run
        monkeypatch.setattr("sys.argv", [
            "cloudsmith_upload.py",
            "--os-version", "2026.01.0+392",
            "--pro-version", "2026.01.0+392.pro5",
            "--current-release-branch", "test",
            "--dry-run"
        ])

        # Should fail with exit code 1 because API key is missing
        exit_code = main()
        assert exit_code == 1

    def test_dry_run_succeeds_with_api_key(self, tmp_path, monkeypatch):
        """Test that dry-run mode succeeds when API key is set."""
        import os
        from cloudsmith_upload import main

        # Create minimal config
        config_data = {
            "s3_source_bucket": "rstudio-ide-build",
            "s3_server_release_bucket": "rstudio-server",
            "s3_desktop_release_bucket": "rstudio-desktop",
            "s3_debug_source_bucket": "rstudio-debug-symbols",
            "s3_debug_dest_bucket": "rstudio-dbginfo",
            "cloudsmith_org": "test-org",
            "files": []
        }

        config_file = tmp_path / "test.json"
        with open(config_file, "w") as f:
            json.dump(config_data, f)

        import binaries.binaries_config
        monkeypatch.setattr(binaries.binaries_config, "get_config_path", lambda branch: config_file)

        # Set CLOUDSMITH_API_KEY
        monkeypatch.setenv("CLOUDSMITH_API_KEY", "test-api-key")

        # Mock sys.argv for dry-run
        monkeypatch.setattr("sys.argv", [
            "cloudsmith_upload.py",
            "--os-version", "2026.01.0+392",
            "--pro-version", "2026.01.0+392.pro5",
            "--current-release-branch", "test",
            "--dry-run"
        ])

        # Should succeed (exit code 0) - no files to upload
        exit_code = main()
        assert exit_code == 0


class TestRealConfigFiles:
    """Test integration with actual configuration files."""

    def test_globemaster_allium_generates_configs(self):
        """Test that globemaster-allium.json can generate binary configs."""
        # Should not raise exceptions
        os_version = parse_os_version("2026.01.0+392")
        pro_version = parse_pro_version("2026.01.0+392.pro5")

        try:
            tasks = get_upload_contexts(
                os_version=os_version,
                pro_version=pro_version,
                current_release_branch="globemaster-allium"
            )

            # Should generate at least some configs
            assert len(tasks) > 0

            # All should be valid UploadContext instances
            assert all(isinstance(c, UploadContext) for c in tasks)

            # All should have valid properties
            for task in tasks:
                assert task.s3_source_path
                assert task.cloudsmith_repo
                assert task.filename
                assert task.file_config.file_type in ["deb", "rpm"]
        except FileNotFoundError:
            pytest.skip("globemaster-allium.json not found")


if __name__ == '__main__':
    pytest.main([__file__, '-v'])
