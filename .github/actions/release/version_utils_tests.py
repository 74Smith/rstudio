#!/usr/bin/env python3
"""
Unit tests for version_utils.py
"""

import pytest
from version_utils import parse_pro_version, parse_os_version, validate_branch_name, ProVersion, OsVersion


class TestParseProVersion:
    """Test the parse_pro_version function."""

    def test_parse_valid_version(self):
        """Test parsing a valid pro version."""
        version_info = parse_pro_version('2026.01.0+392.pro5')

        assert isinstance(version_info, ProVersion)
        assert version_info.file_version == '2026.01.0-392.pro5'  # + converted to -
        assert version_info.full_version == '2026.01.0+392.pro5'  # original
        assert version_info.short_version == '2026.01.0'          # short version
        assert version_info.year == 2026
        assert version_info.month == 1
        assert version_info.patch == 0
        assert version_info.build_number == 392
        assert version_info.pro_number == 5
        assert version_info.build_info == '392.pro5'

    def test_parse_another_valid_version(self):
        """Test parsing another valid pro version."""
        version_info = parse_pro_version('2024.12.1+563.pro2')

        assert version_info.file_version == '2024.12.1-563.pro2'
        assert version_info.full_version == '2024.12.1+563.pro2'
        assert version_info.short_version == '2024.12.1'
        assert version_info.year == 2024
        assert version_info.month == 12

    def test_parse_patch_version_zero(self):
        """Test version with patch number 0."""
        version_info = parse_pro_version('2025.09.0+387.pro2')

        assert version_info.file_version == '2025.09.0-387.pro2'
        assert version_info.full_version == '2025.09.0+387.pro2'
        assert version_info.short_version == '2025.09.0'
        assert version_info.year == 2025
        assert version_info.month == 9

    def test_parse_invalid_format_no_plus(self):
        """Test that versions without + are rejected."""
        with pytest.raises(ValueError, match="Invalid version format"):
            parse_pro_version('2026.01.0-392.pro5')

    def test_parse_invalid_format_no_pro(self):
        """Test that versions without .pro suffix are rejected."""
        with pytest.raises(ValueError, match="Invalid version format"):
            parse_pro_version('2026.01.0+392')

    def test_parse_invalid_format_wrong_date(self):
        """Test that invalid date formats are rejected."""
        invalid_versions = [
            '26.01.0+392.pro5',      # Year too short
            '2026.1.0+392.pro5',     # Month not zero-padded
            '2026.01+392.pro5',      # Missing patch version
            'invalid',                # Completely invalid
            '2026.01.0',             # Missing build info
        ]
        for version in invalid_versions:
            with pytest.raises(ValueError, match="Invalid version format"):
                parse_pro_version(version)

    def test_parse_invalid_month(self):
        """Test that invalid months are rejected."""
        with pytest.raises(ValueError, match="Invalid month"):
            parse_pro_version('2026.13.0+392.pro5')


class TestParseOsVersion:
    """Test the parse_os_version function."""

    def test_parse_full_os_version(self):
        """Test parsing full OS version format."""
        os_version = parse_os_version('2026.01.0-392')

        assert isinstance(os_version, OsVersion)
        assert os_version.year == 2026
        assert os_version.month == 1
        assert os_version.patch == 0
        assert os_version.build_number == 392
        assert os_version.short_version == '2026.01.0'
        assert os_version.full_version == '2026.01.0+392'
        assert os_version.file_version == '2026.01.0-392'
        assert os_version.year_month == '2026.01'

    def test_parse_short_os_version(self):
        """Test parsing short OS version format."""
        os_version = parse_os_version('2025.12')

        assert os_version.year == 2025
        assert os_version.month == 12
        assert os_version.year_month == '2025.12'

    def test_parse_pro_format(self):
        """Test parsing pro version format (for backwards compatibility)."""
        os_version = parse_os_version('2026.01.0+392.pro5')

        assert os_version.year == 2026
        assert os_version.month == 1
        assert os_version.year_month == '2026.01'

    def test_parse_invalid_format(self):
        """Test that invalid formats are rejected."""
        invalid_versions = [
            '2025',              # Missing month
            '25.01',             # Year too short
            '2025.1',            # Month not zero-padded
            'invalid',           # Completely invalid
        ]
        for version in invalid_versions:
            with pytest.raises(ValueError, match="Invalid version format"):
                parse_os_version(version)

    def test_parse_invalid_month(self):
        """Test that invalid months are rejected."""
        with pytest.raises(ValueError, match="Invalid month"):
            parse_os_version('2026.13.0-392')

        with pytest.raises(ValueError, match="Invalid month"):
            parse_os_version('2026.00')


class TestValidateBranchName:
    """Test the validate_branch_name function."""

    def test_validate_valid_branch_names(self):
        """Test that valid branch names pass validation."""
        assert validate_branch_name("cherry-blossom") == "cherry-blossom"
        assert validate_branch_name("ghost-orchid") == "ghost-orchid"
        assert validate_branch_name("lily") == "lily"
        assert validate_branch_name("rose-of-sharon") == "rose-of-sharon"
        assert validate_branch_name("forget-me-not") == "forget-me-not"

    def test_validate_path_traversal_attempts(self):
        """Test that path traversal attempts are rejected."""
        with pytest.raises(ValueError, match="Invalid branch name"):
            validate_branch_name("../etc/passwd")

        with pytest.raises(ValueError, match="Invalid branch name"):
            validate_branch_name("../../secret")

        with pytest.raises(ValueError, match="Invalid branch name"):
            validate_branch_name("./file")

    def test_validate_uppercase_rejected(self):
        """Test that uppercase characters are rejected."""
        with pytest.raises(ValueError, match="Invalid branch name"):
            validate_branch_name("Cherry-Blossom")

        with pytest.raises(ValueError, match="Invalid branch name"):
            validate_branch_name("ALLCAPS")

    def test_validate_special_characters_rejected(self):
        """Test that special characters are rejected."""
        with pytest.raises(ValueError, match="Invalid branch name"):
            validate_branch_name("cherry_blossom")

        with pytest.raises(ValueError, match="Invalid branch name"):
            validate_branch_name("cherry/blossom")

        with pytest.raises(ValueError, match="Invalid branch name"):
            validate_branch_name("cherry blossom")

        with pytest.raises(ValueError, match="Invalid branch name"):
            validate_branch_name("cherry.blossom")

    def test_validate_hyphen_edge_cases(self):
        """Test edge cases with hyphens."""
        with pytest.raises(ValueError, match="Invalid branch name"):
            validate_branch_name("-cherry")

        with pytest.raises(ValueError, match="Invalid branch name"):
            validate_branch_name("cherry-")

        with pytest.raises(ValueError, match="Invalid branch name"):
            validate_branch_name("cherry--blossom")

    def test_validate_too_short(self):
        """Test that single character names are rejected."""
        with pytest.raises(ValueError, match="too short"):
            validate_branch_name("a")


if __name__ == '__main__':
    pytest.main([__file__, '-v'])
