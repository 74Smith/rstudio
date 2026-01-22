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
from pydantic import ValidationError
from unittest.mock import AsyncMock, MagicMock, patch

import sys
from pathlib import Path

# Import version utilities
sys.path.insert(0, str(Path(__file__).parent.parent.parent))
from version_utils import parse_pro_version, parse_os_version

from cloudsmith_upload import (
    BinariesConfig,
    BinaryConfig,
    Build,
    Distribution,
    Namespace,
    Product,
    get_binary_configs,
    load_binaries_config,
    download_binary_async,
    upload_to_cloudsmith_async,
    process_binary_async,
    process_all_binaries,
    check_cloudsmith_package_exists,
    verify_cloudsmith_packages,
)


class TestBinaryConfigFields:
    """Test BinaryConfig stores required fields correctly."""

    def test_package_name_stored(self):
        """Test that package name is stored correctly."""
        config = BinaryConfig(
            s3_path="server/jammy/amd64/rstudio-server-2026.01.0-392-amd64.deb",
            owner="posit",
            repo="open",
            cloudsmith_repo="posit/open/ubuntu/jammy",
            package_name="rstudio-server",
            cloudsmith_version="2026.01.0+392"
        )
        assert config.package_name == "rstudio-server"

    def test_cloudsmith_version_stored(self):
        """Test that cloudsmith version is stored correctly."""
        config = BinaryConfig(
            s3_path="server/jammy/amd64/rstudio-server-2026.01.0-392-amd64.deb",
            owner="posit",
            repo="open",
            cloudsmith_repo="posit/open/ubuntu/jammy",
            package_name="rstudio-server",
            cloudsmith_version="2026.01.0+392"
        )
        assert config.cloudsmith_version == "2026.01.0+392"

    def test_package_name_with_suffix(self):
        """Test package name with suffix like 'rhel' is stored correctly."""
        config = BinaryConfig(
            s3_path="server/rhel9/x86_64/rstudio-server-rhel-2026.01.0-392-1-x86_64.rpm",
            owner="posit",
            repo="open",
            cloudsmith_repo="posit/open/el/9",
            package_name="rstudio-server-rhel",
            cloudsmith_version="2026.01.0+392"
        )
        assert config.package_name == "rstudio-server-rhel"

    def test_pro_version_stored(self):
        """Test that pro version with pro suffix is stored correctly."""
        config = BinaryConfig(
            s3_path="server/jammy/amd64/rstudio-workbench-2026.01.0-392.pro5-amd64.deb",
            owner="posit",
            repo="pro",
            cloudsmith_repo="posit/pro/ubuntu/jammy",
            package_name="rstudio-workbench",
            cloudsmith_version="2026.01.0+392.pro5"
        )
        assert config.cloudsmith_version == "2026.01.0+392.pro5"

    def test_owner_repo_property(self):
        """Test that owner_repo property returns correct format."""
        config = BinaryConfig(
            s3_path="server/jammy/amd64/rstudio-server-2026.01.0-392-amd64.deb",
            owner="posit",
            repo="open",
            cloudsmith_repo="posit/open/ubuntu/jammy",
            package_name="rstudio-server",
            cloudsmith_version="2026.01.0+392"
        )
        assert config.owner_repo == "posit/open"


class TestPydanticModels:
    """Test that Pydantic models validate correctly."""

    def test_build_model_valid(self):
        """Test Build model with valid data."""
        build = Build(
            s3_build="jammy",
            cloudsmith_targets=["bookworm", "trixie"]
        )
        assert build.s3_build == "jammy"
        assert len(build.cloudsmith_targets) == 2

    def test_build_model_missing_field(self):
        """Test Build model fails with missing required field."""
        with pytest.raises(ValidationError):
            Build(s3_build="jammy")  # Missing cloudsmith_targets

    def test_distribution_model_valid(self):
        """Test Distribution model with valid data."""
        distro = Distribution(
            family="ubuntu",
            arch="amd64",
            builds=[
                Build(s3_build="jammy", cloudsmith_targets=["jammy", "noble"])
            ]
        )
        assert distro.family == "ubuntu"
        assert distro.arch == "amd64"
        assert len(distro.builds) == 1

    def test_distribution_model_with_package_override(self):
        """Test Distribution model with package name override."""
        distro = Distribution(
            family="el",
            arch="x86_64",
            package_name="rstudio-server-rhel",
            builds=[
                Build(s3_build="rhel8", cloudsmith_targets=["8"])
            ]
        )
        assert distro.package_name == "rstudio-server-rhel"

    def test_distribution_get_package_name_with_parent(self):
        """Test Distribution.get_package_name() uses parent product's package name."""
        product = Product(
            namespace=Namespace.OPEN,
            s3_type="server",
            package_name="rstudio-server",
            distributions=[
                Distribution(
                    family="ubuntu",
                    arch="amd64",
                    builds=[Build(s3_build="jammy", cloudsmith_targets=["jammy"])]
                )
            ]
        )

        # Set up parent reference
        distro = product.distributions[0]
        distro._product = product

        # Should use product's package name since distro has no override
        assert distro.get_package_name() == "rstudio-server"

    def test_distribution_get_package_name_with_override(self):
        """Test Distribution.get_package_name() uses override when present."""
        product = Product(
            namespace=Namespace.OPEN,
            s3_type="server",
            package_name="rstudio-server",
            distributions=[
                Distribution(
                    family="el",
                    arch="x86_64",
                    package_name="rstudio-server-rhel",
                    builds=[Build(s3_build="rhel8", cloudsmith_targets=["8"])]
                )
            ]
        )

        # Set up parent reference
        distro = product.distributions[0]
        distro._product = product

        # Should use distro's override
        assert distro.get_package_name() == "rstudio-server-rhel"

    def test_distribution_file_extension_deb(self):
        """Test Distribution.file_extension returns 'deb' for amd64 architecture."""
        distro = Distribution(
            family="ubuntu",
            arch="amd64",
            builds=[Build(s3_build="jammy", cloudsmith_targets=["jammy"])]
        )
        assert distro.file_extension == "deb"

    def test_distribution_file_extension_rpm(self):
        """Test Distribution.file_extension returns 'rpm' for x86_64 architecture."""
        distro = Distribution(
            family="el",
            arch="x86_64",
            builds=[Build(s3_build="rhel9", cloudsmith_targets=["9"])]
        )
        assert distro.file_extension == "rpm"

    def test_product_model_valid(self):
        """Test Product model with valid data."""
        product = Product(
            namespace=Namespace.OPEN,
            s3_type="electron",
            package_name="rstudio",
            distributions=[
                Distribution(
                    family="ubuntu",
                    arch="amd64",
                    builds=[
                        Build(s3_build="jammy", cloudsmith_targets=["jammy"])
                    ]
                )
            ]
        )
        assert product.namespace == Namespace.OPEN
        assert product.s3_type == "electron"
        assert len(product.distributions) == 1

    def test_product_model_accepts_string_namespace(self):
        """Test Product model accepts namespace as string and converts to enum."""
        product = Product(
            namespace="pro",
            s3_type="server",
            package_name="rstudio-workbench",
            distributions=[
                Distribution(
                    family="ubuntu",
                    arch="amd64",
                    builds=[
                        Build(s3_build="jammy", cloudsmith_targets=["jammy"])
                    ]
                )
            ]
        )
        assert product.namespace == Namespace.PRO

    def test_product_model_rejects_invalid_namespace(self):
        """Test Product model rejects invalid namespace values."""
        with pytest.raises(ValidationError):
            Product(
                namespace="invalid",
                s3_type="server",
                package_name="test",
                distributions=[]
            )

    def test_binaries_config_model_valid(self):
        """Test BinariesConfig model with valid data."""
        config = BinariesConfig(
            cloudsmith_org="posit",
            products={
                "test_product": Product(
                    namespace=Namespace.OPEN,
                    s3_type="server",
                    package_name="test-package",
                    distributions=[
                        Distribution(
                            family="ubuntu",
                            arch="amd64",
                            builds=[
                                Build(s3_build="jammy", cloudsmith_targets=["jammy"])
                            ]
                        )
                    ]
                )
            }
        )
        assert config.cloudsmith_org == "posit"
        assert "test_product" in config.products


class TestBinaryConfig:
    """Test BinaryConfig class properties."""

    def test_filename_extraction(self):
        """Test that filename is correctly extracted from s3_path."""
        config = BinaryConfig(
            s3_path="electron/jammy/amd64/rstudio-2026.01.0-392-amd64.deb",
            owner="posit",
            repo="open",
            cloudsmith_repo="posit/open/ubuntu/jammy",
            package_name="rstudio",
            cloudsmith_version="2026.01.0+392"
        )
        assert config.filename == "rstudio-2026.01.0-392-amd64.deb"

    def test_package_type_deb(self):
        """Test package type inference for .deb files."""
        config = BinaryConfig(
            s3_path="server/jammy/amd64/rstudio-server-2026.01.0-392-amd64.deb",
            owner="posit",
            repo="open",
            cloudsmith_repo="posit/open/ubuntu/jammy",
            package_name="rstudio-server",
            cloudsmith_version="2026.01.0+392"
        )
        assert config.package_type == "deb"

    def test_package_type_rpm(self):
        """Test package type inference for .rpm files."""
        config = BinaryConfig(
            s3_path="server/rhel9/x86_64/rstudio-server-rhel-2026.01.0-392-x86_64.rpm",
            owner="posit",
            repo="open",
            cloudsmith_repo="posit/open/el/9",
            package_name="rstudio-server-rhel",
            cloudsmith_version="2026.01.0+392"
        )
        assert config.package_type == "rpm"

    def test_package_type_invalid(self):
        """Test that invalid package extension raises error."""
        config = BinaryConfig(
            s3_path="server/jammy/amd64/rstudio-server-2026.01.0-392.tar.gz",
            owner="posit",
            repo="open",
            cloudsmith_repo="posit/open/ubuntu/jammy",
            package_name="rstudio-server",
            cloudsmith_version="2026.01.0+392"
        )
        with pytest.raises(ValueError, match="Unable to infer package type"):
            _ = config.package_type


class TestLoadBinariesConfig:
    """Test loading and validating binaries configuration files."""

    def test_load_valid_config(self, tmp_path):
        """Test loading a valid configuration file."""
        config_data = {
            "cloudsmith_org": "test-org",
            "products": {
                "test_product": {
                    "namespace": "open",
                    "s3_type": "server",
                    "package_name": "test-package",
                    "distributions": [
                        {
                            "family": "ubuntu",
                            "arch": "amd64",
                            "builds": [
                                {
                                    "s3_build": "jammy",
                                    "cloudsmith_targets": ["jammy"]
                                }
                            ]
                        }
                    ]
                }
            }
        }

        config_file = tmp_path / "test_config.json"
        with open(config_file, "w") as f:
            json.dump(config_data, f)

        config = load_binaries_config(config_file)
        assert isinstance(config, BinariesConfig)
        assert config.cloudsmith_org == "test-org"
        assert "test_product" in config.products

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
            # Missing 'products' key
        }

        config_file = tmp_path / "invalid_schema.json"
        with open(config_file, "w") as f:
            json.dump(config_data, f)

        with pytest.raises(ValidationError):
            load_binaries_config(config_file)


class TestGetBinaryConfigs:
    """Test binary configuration generation."""

    def test_get_binary_configs_basic(self, tmp_path):
        """Test basic binary config generation."""
        config_data = {
            "cloudsmith_org": "test-org",
            "products": {
                "test_desktop": {
                    "namespace": "open",
                    "s3_type": "electron",
                    "package_name": "rstudio",
                    "distributions": [
                        {
                            "family": "ubuntu",
                            "arch": "amd64",
                            "builds": [
                                {
                                    "s3_build": "jammy",
                                    "cloudsmith_targets": ["jammy", "noble"]
                                }
                            ]
                        }
                    ]
                }
            }
        }

        config_file = tmp_path / "test.json"
        with open(config_file, "w") as f:
            json.dump(config_data, f)

        os_version = parse_os_version("2026.01.0+392")
        pro_version = parse_pro_version("2026.01.0+392.pro5")

        configs = get_binary_configs(
            os_version=os_version,
            pro_version=pro_version,
            current_release_branch="test",
            config_path=config_file
        )

        # Should generate 2 configs (one for each cloudsmith target)
        assert len(configs) == 2
        assert all(isinstance(c, BinaryConfig) for c in configs)

        # Check that paths are constructed correctly
        assert all("electron/jammy/amd64" in c.s3_path for c in configs)
        assert all("rstudio-2026.01.0-392-amd64.deb" in c.s3_path for c in configs)

        # Check cloudsmith repos
        repos = [c.cloudsmith_repo for c in configs]
        assert "test-org/open/ubuntu/jammy" in repos
        assert "test-org/open/ubuntu/noble" in repos

    def test_get_binary_configs_uses_pro_version(self, tmp_path):
        """Test that pro version is used when namespace is 'pro'."""
        config_data = {
            "cloudsmith_org": "test-org",
            "products": {
                "test_pro": {
                    "namespace": "pro",
                    "s3_type": "server",
                    "package_name": "rstudio-workbench",
                    "distributions": [
                        {
                            "family": "ubuntu",
                            "arch": "amd64",
                            "builds": [
                                {
                                    "s3_build": "jammy",
                                    "cloudsmith_targets": ["jammy"]
                                }
                            ]
                        }
                    ]
                }
            }
        }

        config_file = tmp_path / "test.json"
        with open(config_file, "w") as f:
            json.dump(config_data, f)

        os_version = parse_os_version("2026.01.0+392")
        pro_version = parse_pro_version("2026.01.0+392.pro5")

        configs = get_binary_configs(
            os_version=os_version,
            pro_version=pro_version,
            current_release_branch="test",
            config_path=config_file
        )

        assert len(configs) == 1
        # Should use pro_version in filename
        assert "rstudio-workbench-2026.01.0-392.pro5-amd64.deb" in configs[0].s3_path

    def test_get_binary_configs_package_name_override(self, tmp_path):
        """Test that distribution-level package name overrides product default."""
        config_data = {
            "cloudsmith_org": "test-org",
            "products": {
                "test_server": {
                    "namespace": "open",
                    "s3_type": "server",
                    "package_name": "rstudio-server",
                    "distributions": [
                        {
                            "family": "el",
                            "arch": "x86_64",
                            "package_name": "rstudio-server-rhel",
                            "builds": [
                                {
                                    "s3_build": "rhel9",
                                    "cloudsmith_targets": ["9"]
                                }
                            ]
                        }
                    ]
                }
            }
        }

        config_file = tmp_path / "test.json"
        with open(config_file, "w") as f:
            json.dump(config_data, f)

        os_version = parse_os_version("2026.01.0+392")
        pro_version = parse_pro_version("2026.01.0+392.pro5")

        configs = get_binary_configs(
            os_version=os_version,
            pro_version=pro_version,
            current_release_branch="test",
            config_path=config_file
        )

        assert len(configs) == 1
        # Should use overridden package name
        assert "rstudio-server-rhel-2026.01.0-392-x86_64.rpm" in configs[0].s3_path

    def test_get_binary_configs_rpm_extension(self, tmp_path):
        """Test that x86_64 architecture generates .rpm files."""
        config_data = {
            "cloudsmith_org": "test-org",
            "products": {
                "test_rpm": {
                    "namespace": "open",
                    "s3_type": "server",
                    "package_name": "rstudio-server",
                    "distributions": [
                        {
                            "family": "el",
                            "arch": "x86_64",
                            "builds": [
                                {
                                    "s3_build": "rhel9",
                                    "cloudsmith_targets": ["9"]
                                }
                            ]
                        }
                    ]
                }
            }
        }

        config_file = tmp_path / "test.json"
        with open(config_file, "w") as f:
            json.dump(config_data, f)

        os_version = parse_os_version("2026.01.0+392")
        pro_version = parse_pro_version("2026.01.0+392.pro5")

        configs = get_binary_configs(
            os_version=os_version,
            pro_version=pro_version,
            current_release_branch="test",
            config_path=config_file
        )

        assert len(configs) == 1
        assert configs[0].filename.endswith(".rpm")
        assert "x86_64" in configs[0].s3_path


class TestCloudsmithChecking:
    """Test Cloudsmith package existence checking functionality."""

    @pytest.mark.asyncio
    async def test_check_cloudsmith_package_exists_deb(self):
        """Test checking if a DEB package exists in Cloudsmith."""
        config = BinaryConfig(
            s3_path="server/jammy/amd64/rstudio-server-2026.01.0-392-amd64.deb",
            owner="posit",
            repo="open",
            cloudsmith_repo="posit/open/ubuntu/jammy",
            package_name="rstudio-server",
            cloudsmith_version="2026.01.0+392"
        )

        with patch('cloudsmith_upload.asyncio.create_subprocess_exec') as mock_exec:
            mock_process = AsyncMock()
            mock_process.communicate.return_value = (b'[{"name": "rstudio-server", "version": "2026.01.0+392"}]', b'')
            mock_process.returncode = 0
            mock_exec.return_value = mock_process

            exists, filename = await check_cloudsmith_package_exists(config)

            assert exists is True
            assert filename == "rstudio-server-2026.01.0-392-amd64.deb"

            # Verify that the command uses owner_repo property
            mock_exec.assert_called_once()
            call_args = mock_exec.call_args[0]
            # Command is: cloudsmith list packages posit/open --query ...
            assert call_args[3] == "posit/open"  # Should be just OWNER/REPO, not posit/open/ubuntu/jammy

    @pytest.mark.asyncio
    async def test_check_cloudsmith_package_not_exists(self):
        """Test checking when package doesn't exist in Cloudsmith."""
        config = BinaryConfig(
            s3_path="server/jammy/amd64/rstudio-server-2026.01.0-392-amd64.deb",
            owner="posit",
            repo="open",
            cloudsmith_repo="posit/open/ubuntu/jammy",
            package_name="rstudio-server",
            cloudsmith_version="2026.01.0+392"
        )

        with patch('cloudsmith_upload.asyncio.create_subprocess_exec') as mock_exec:
            mock_process = AsyncMock()
            mock_process.communicate.return_value = (b'[]', b'')
            mock_process.returncode = 0
            mock_exec.return_value = mock_process

            exists, filename = await check_cloudsmith_package_exists(config)

            assert exists is False
            assert filename == "rstudio-server-2026.01.0-392-amd64.deb"

    @pytest.mark.asyncio
    async def test_check_cloudsmith_package_exists_rpm(self):
        """Test checking if an RPM package exists in Cloudsmith."""
        config = BinaryConfig(
            s3_path="server/rhel9/x86_64/rstudio-server-rhel-2026.01.0-392-1-x86_64.rpm",
            owner="posit",
            repo="open",
            cloudsmith_repo="posit/open/el/9",
            package_name="rstudio-server-rhel",
            cloudsmith_version="2026.01.0+392"
        )

        with patch('cloudsmith_upload.asyncio.create_subprocess_exec') as mock_exec:
            mock_process = AsyncMock()
            mock_process.communicate.return_value = (b'[{"name": "rstudio-server-rhel", "version": "2026.01.0+392"}]', b'')
            mock_process.returncode = 0
            mock_exec.return_value = mock_process

            exists, filename = await check_cloudsmith_package_exists(config)

            assert exists is True
            assert filename == "rstudio-server-rhel-2026.01.0-392-1-x86_64.rpm"

    @pytest.mark.asyncio
    async def test_verify_cloudsmith_packages_mixed(self):
        """Test verifying multiple packages with some existing and some not."""
        configs = [
            BinaryConfig(
                s3_path="server/jammy/amd64/rstudio-server-2026.01.0-392-amd64.deb",
                owner="posit",
                repo="open",
                cloudsmith_repo="posit/open/ubuntu/jammy",
                package_name="rstudio-server",
                cloudsmith_version="2026.01.0+392"
            ),
            BinaryConfig(
                s3_path="server/noble/amd64/rstudio-server-2026.01.0-392-amd64.deb",
                owner="posit",
                repo="open",
                cloudsmith_repo="posit/open/ubuntu/noble",
                package_name="rstudio-server",
                cloudsmith_version="2026.01.0+392"
            ),
        ]

        with patch('cloudsmith_upload.check_cloudsmith_package_exists') as mock_check:
            # First package exists, second doesn't
            mock_check.side_effect = [
                (True, "rstudio-server-2026.01.0-392-amd64.deb"),
                (False, "rstudio-server-2026.01.0-392-amd64.deb"),
            ]

            packages_to_upload, existing_packages = await verify_cloudsmith_packages(configs)

            assert len(packages_to_upload) == 1
            assert len(existing_packages) == 1
            assert packages_to_upload[0].cloudsmith_repo == "posit/open/ubuntu/noble"

    @pytest.mark.asyncio
    async def test_check_cloudsmith_package_exists_raises_on_command_failure(self):
        """Test that check raises RuntimeError when cloudsmith command fails."""
        config = BinaryConfig(
            s3_path="server/jammy/amd64/rstudio-server-2026.01.0-392-amd64.deb",
            owner="posit",
            repo="open",
            cloudsmith_repo="posit/open/ubuntu/jammy",
            package_name="rstudio-server",
            cloudsmith_version="2026.01.0+392"
        )

        with patch('cloudsmith_upload.asyncio.create_subprocess_exec') as mock_exec:
            mock_process = AsyncMock()
            mock_process.communicate.return_value = (b'', b'Invalid credentials')
            mock_process.returncode = 1
            mock_exec.return_value = mock_process

            with pytest.raises(RuntimeError, match="Failed to check Cloudsmith"):
                await check_cloudsmith_package_exists(config)

    @pytest.mark.asyncio
    async def test_verify_cloudsmith_packages_halts_on_check_failure(self):
        """Test that verify halts when any check fails."""
        configs = [
            BinaryConfig(
                s3_path="server/jammy/amd64/rstudio-server-2026.01.0-392-amd64.deb",
                owner="posit",
                repo="open",
                cloudsmith_repo="posit/open/ubuntu/jammy",
                package_name="rstudio-server",
                cloudsmith_version="2026.01.0+392"
            ),
        ]

        with patch('cloudsmith_upload.check_cloudsmith_package_exists') as mock_check:
            # Simulate check failure
            mock_check.side_effect = RuntimeError("Connection failed")

            with pytest.raises(RuntimeError, match="Connection failed"):
                await verify_cloudsmith_packages(configs)


class TestRealConfigFiles:
    """Test that actual configuration files in the repo are valid."""

    def test_all_binaries_configs_are_valid(self):
        """Test that all binaries/*.json files can be loaded and validated."""
        binaries_dir = Path(__file__).parent / "binaries"

        if not binaries_dir.exists():
            pytest.skip("No binaries directory found")

        json_files = list(binaries_dir.glob("*.json"))

        if not json_files:
            pytest.skip("No JSON files found in binaries directory")

        for config_file in json_files:
            config = load_binaries_config(config_file)

            assert isinstance(config, BinariesConfig)
            assert config.cloudsmith_org  # Should have org
            assert config.products  # Should have at least one product

            for _, product in config.products.items():
                assert isinstance(product.namespace, Namespace)
                assert product.namespace in [Namespace.OPEN, Namespace.PRO]
                assert product.s3_type in ["electron", "server"]
                assert product.package_name
                assert product.distributions

                # Validate distributions
                for distro in product.distributions:
                    assert distro.family
                    assert distro.arch in ["amd64", "x86_64"]
                    assert distro.builds

                    # Validate builds
                    for build in distro.builds:
                        assert build.s3_build
                        assert build.cloudsmith_targets

    def test_globemaster_allium_generates_configs(self):
        """Test that globemaster-allium.json can generate binary configs."""
        config_file = Path(__file__).parent / "binaries" / "globemaster-allium.json"

        if not config_file.exists():
            pytest.skip("globemaster-allium.json not found")

        # Should not raise exceptions
        os_version = parse_os_version("2026.01.0+392")
        pro_version = parse_pro_version("2026.01.0+392.pro5")

        configs = get_binary_configs(
            os_version=os_version,
            pro_version=pro_version,
            current_release_branch="globemaster-allium"
        )

        # Should generate at least some configs
        assert len(configs) > 0

        # All should be valid BinaryConfig instances
        assert all(isinstance(c, BinaryConfig) for c in configs)

        # All should have valid properties
        for config in configs:
            assert config.s3_path
            assert config.cloudsmith_repo
            assert config.filename
            assert config.package_type in ["deb", "rpm"]


if __name__ == '__main__':
    pytest.main([__file__, '-v'])
