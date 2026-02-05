#!/usr/bin/env python3
"""
Tests for check_downloads_json.py
"""
import pytest
from unittest.mock import patch, MagicMock
import json
from check_downloads_json import (
    check_downloads_json,
    fetch_downloads_json,
    verify_version
)


# Sample test data matching the structure of downloads.json
SAMPLE_DOWNLOADS_JSON = {
    "rstudio": {
        "open_source": {
            "stable": {
                "version": "2026.01.0+392"
            }
        },
        "pro": {
            "stable": {
                "version": "2026.01.0+392.pro5"
            }
        }
    }
}


def test_fetch_downloads_json_success():
    """Test successful fetch of downloads.json."""
    mock_response = MagicMock()
    mock_response.read.return_value = json.dumps(SAMPLE_DOWNLOADS_JSON).encode('utf-8')
    mock_response.__enter__.return_value = mock_response
    mock_response.__exit__.return_value = None

    with patch('check_downloads_json.urlopen', return_value=mock_response):
        result = fetch_downloads_json()

    assert result == SAMPLE_DOWNLOADS_JSON


def test_verify_version_match():
    """Test verify_version when versions match."""
    result = verify_version(
        SAMPLE_DOWNLOADS_JSON,
        ['rstudio', 'open_source', 'stable', 'version'],
        '2026.01.0+392',
        'Test Label'
    )
    assert result is True


def test_verify_version_mismatch():
    """Test verify_version when versions don't match."""
    result = verify_version(
        SAMPLE_DOWNLOADS_JSON,
        ['rstudio', 'open_source', 'stable', 'version'],
        '2025.12.0+100',
        'Test Label'
    )
    assert result is False


def test_verify_version_missing_key():
    """Test verify_version when a key is missing."""
    result = verify_version(
        SAMPLE_DOWNLOADS_JSON,
        ['rstudio', 'nonexistent', 'stable', 'version'],
        '2026.01.0+392',
        'Test Label'
    )
    assert result is False


def test_check_downloads_json_success():
    """Test check_downloads_json with matching versions."""
    mock_response = MagicMock()
    mock_response.read.return_value = json.dumps(SAMPLE_DOWNLOADS_JSON).encode('utf-8')
    mock_response.__enter__.return_value = mock_response
    mock_response.__exit__.return_value = None

    with patch('check_downloads_json.urlopen', return_value=mock_response):
        result = check_downloads_json('2026.01.0+392', '2026.01.0+392.pro5')

    assert result is True


def test_check_downloads_json_os_version_mismatch():
    """Test check_downloads_json when OS version doesn't match."""
    mock_response = MagicMock()
    mock_response.read.return_value = json.dumps(SAMPLE_DOWNLOADS_JSON).encode('utf-8')
    mock_response.__enter__.return_value = mock_response
    mock_response.__exit__.return_value = None

    with patch('check_downloads_json.urlopen', return_value=mock_response):
        result = check_downloads_json('2025.12.0+100', '2026.01.0+392.pro5')

    assert result is False


def test_check_downloads_json_pro_version_mismatch():
    """Test check_downloads_json when Pro version doesn't match."""
    mock_response = MagicMock()
    mock_response.read.return_value = json.dumps(SAMPLE_DOWNLOADS_JSON).encode('utf-8')
    mock_response.__enter__.return_value = mock_response
    mock_response.__exit__.return_value = None

    with patch('check_downloads_json.urlopen', return_value=mock_response):
        result = check_downloads_json('2026.01.0+392', '2025.12.0+100.pro1')

    assert result is False


def test_check_downloads_json_fetch_failure():
    """Test check_downloads_json when fetch fails."""
    with patch('check_downloads_json.fetch_downloads_json', side_effect=Exception("Network error")):
        result = check_downloads_json('2026.01.0+392', '2026.01.0+392.pro5')

    assert result is False


def test_check_downloads_json_invalid_json():
    """Test check_downloads_json with invalid JSON structure."""
    invalid_json = {"rstudio": {}}

    mock_response = MagicMock()
    mock_response.read.return_value = json.dumps(invalid_json).encode('utf-8')
    mock_response.__enter__.return_value = mock_response
    mock_response.__exit__.return_value = None

    with patch('check_downloads_json.urlopen', return_value=mock_response):
        result = check_downloads_json('2026.01.0+392', '2026.01.0+392.pro5')

    assert result is False


if __name__ == "__main__":
    pytest.main([__file__, "-v"])
