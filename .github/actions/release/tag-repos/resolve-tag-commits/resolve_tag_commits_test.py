#!/usr/bin/env python3
"""
Tests for resolve_tag_commits.py
"""
import base64
from unittest.mock import patch, MagicMock

import pytest

from resolve_tag_commits import (
    derive_versions,
    resolve_pro_sha,
    resolve_os_sha,
    resolve_tag_commits,
)


def _mock_response(status_code=200, json_data=None):
    """Create a mock requests response."""
    resp = MagicMock()
    resp.status_code = status_code
    resp.json.return_value = json_data or {}
    resp.raise_for_status.side_effect = (
        None if status_code == 200 else Exception(f"HTTP {status_code}")
    )
    return resp


def _b64(text: str) -> str:
    """Base64 encode a string."""
    return base64.b64encode(text.encode()).decode()


# --- derive_versions tests ---


def test_derive_versions():
    """Test version derivation from a Pro version string."""
    os_version, pro_tag, os_tag, build_filename = derive_versions(
        "2026.01.0+392.pro5"
    )
    assert os_version == "2026.01.0+392"
    assert pro_tag == "v2026.01.0+392.pro5"
    assert os_tag == "v2026.01.0+392"
    assert build_filename == "2026-01-0-392-pro5"


def test_derive_versions_different_numbers():
    """Test version derivation with different version numbers."""
    os_version, pro_tag, os_tag, build_filename = derive_versions(
        "2025.12.1+100.pro1"
    )
    assert os_version == "2025.12.1+100"
    assert pro_tag == "v2025.12.1+100.pro1"
    assert os_tag == "v2025.12.1+100"
    assert build_filename == "2025-12-1-100-pro1"


def test_derive_versions_invalid():
    """Test that invalid version raises ValueError."""
    with pytest.raises(ValueError, match="Invalid version format"):
        derive_versions("invalid-version")


# --- resolve_pro_sha tests ---


BUILD_FILE_CONTENT = """---
version: 2026.01.0+392.pro5
commit: "fake-pro-sha-1234"
date: 2026-01-15
---
"""


@patch("resolve_tag_commits.requests.get")
def test_resolve_pro_sha_success(mock_get):
    """Test successful Pro SHA resolution."""
    # First call: list platform directories
    mock_get.side_effect = [
        _mock_response(
            json_data=[
                {"name": "jammy", "type": "dir"},
                {"name": "rhel9", "type": "dir"},
            ]
        ),
        # Second call: try first platform (not found)
        _mock_response(status_code=404),
        # Third call: try second platform (found)
        _mock_response(
            json_data={"content": _b64(BUILD_FILE_CONTENT)}
        ),
    ]

    sha = resolve_pro_sha("cherry-blossom", "2026-01-0-392-pro5")
    assert sha == "fake-pro-sha-1234"


@patch("resolve_tag_commits.requests.get")
def test_resolve_pro_sha_unquoted_commit(mock_get):
    """Test Pro SHA resolution when commit value has no quotes."""
    unquoted_content = "---\nversion: 2026.01.0+392.pro5\ncommit: fake-pro-sha-1234\ndate: 2026-01-15\n---\n"
    mock_get.side_effect = [
        _mock_response(
            json_data=[{"name": "jammy", "type": "dir"}]
        ),
        _mock_response(
            json_data={"content": _b64(unquoted_content)}
        ),
    ]

    sha = resolve_pro_sha("cherry-blossom", "2026-01-0-392-pro5")
    assert sha == "fake-pro-sha-1234"


@patch("resolve_tag_commits.requests.get")
def test_resolve_pro_sha_found_first_platform(mock_get):
    """Test Pro SHA found in the first platform directory."""
    mock_get.side_effect = [
        _mock_response(
            json_data=[
                {"name": "jammy", "type": "dir"},
            ]
        ),
        _mock_response(
            json_data={"content": _b64(BUILD_FILE_CONTENT)}
        ),
    ]

    sha = resolve_pro_sha("cherry-blossom", "2026-01-0-392-pro5")
    assert sha == "fake-pro-sha-1234"


@patch("resolve_tag_commits.requests.get")
def test_resolve_pro_sha_missing_build_file(mock_get):
    """Test error when build file is not found in any platform."""
    mock_get.side_effect = [
        _mock_response(
            json_data=[
                {"name": "jammy", "type": "dir"},
                {"name": "rhel9", "type": "dir"},
            ]
        ),
        _mock_response(status_code=404),
        _mock_response(status_code=404),
    ]

    with pytest.raises(RuntimeError, match="Could not find build file"):
        resolve_pro_sha("cherry-blossom", "2026-01-0-392-pro5")


@patch("resolve_tag_commits.requests.get")
def test_resolve_pro_sha_empty_commit_field(mock_get):
    """Test error when commit field is empty in the build file."""
    empty_commit_content = "---\nversion: 2026.01.0+392.pro5\ncommit: \ndate: 2026-01-15\n---\n"
    mock_get.side_effect = [
        _mock_response(
            json_data=[{"name": "jammy", "type": "dir"}]
        ),
        _mock_response(
            json_data={"content": _b64(empty_commit_content)}
        ),
    ]

    with pytest.raises(RuntimeError, match="Empty commit field"):
        resolve_pro_sha("cherry-blossom", "2026-01-0-392-pro5")


@patch("resolve_tag_commits.requests.get")
def test_resolve_pro_sha_no_platforms(mock_get):
    """Test error when no platform directories are found."""
    mock_get.side_effect = [
        _mock_response(json_data=[]),
    ]

    with pytest.raises(RuntimeError, match="No platform directories found"):
        resolve_pro_sha("cherry-blossom", "2026-01-0-392-pro5")


# --- resolve_os_sha tests ---


@patch("resolve_tag_commits.requests.get")
def test_resolve_os_sha_success(mock_get):
    """Test successful OS SHA resolution."""
    mock_get.return_value = _mock_response(
        json_data={"content": _b64("fake-os-sha-5678\n")}
    )

    sha = resolve_os_sha("fake-pro-sha-1234")
    assert sha == "fake-os-sha-5678"


@patch("resolve_tag_commits.requests.get")
def test_resolve_os_sha_empty_version_file(mock_get):
    """Test error when upstream/VERSION is empty."""
    mock_get.return_value = _mock_response(
        json_data={"content": _b64("  \n")}
    )

    with pytest.raises(RuntimeError, match="upstream/VERSION is empty"):
        resolve_os_sha("fake-pro-sha-1234")


@patch("resolve_tag_commits.requests.get")
def test_resolve_os_sha_no_content(mock_get):
    """Test error when upstream/VERSION response has no content."""
    mock_get.return_value = _mock_response(
        json_data={"content": ""}
    )

    with pytest.raises(RuntimeError, match="Could not read upstream/VERSION"):
        resolve_os_sha("fake-pro-sha-1234")


# --- resolve_tag_commits (integration) tests ---


@patch("resolve_tag_commits.resolve_os_sha")
@patch("resolve_tag_commits.resolve_pro_sha")
def test_resolve_tag_commits_success(mock_pro, mock_os):
    """Test full resolve_tag_commits flow."""
    mock_pro.return_value = "abc123"
    mock_os.return_value = "def456"

    pro_sha, os_sha, pro_tag, os_tag = resolve_tag_commits(
        "2026.01.0+392.pro5", "cherry-blossom"
    )

    assert pro_sha == "abc123"
    assert os_sha == "def456"
    assert pro_tag == "v2026.01.0+392.pro5"
    assert os_tag == "v2026.01.0+392"

    mock_pro.assert_called_once_with("cherry-blossom", "2026-01-0-392-pro5")
    mock_os.assert_called_once_with("abc123")


def test_resolve_tag_commits_invalid_branch():
    """Test that invalid branch name raises ValueError."""
    with pytest.raises(ValueError, match="Invalid branch name"):
        resolve_tag_commits("2026.01.0+392.pro5", "../etc/passwd")


if __name__ == "__main__":
    pytest.main([__file__, "-v"])
