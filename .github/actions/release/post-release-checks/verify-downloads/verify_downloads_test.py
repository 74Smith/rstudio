#!/usr/bin/env python3
"""
Tests for verify_downloads.py
"""
import pytest
from unittest.mock import patch, MagicMock, mock_open
import hashlib
import verify_downloads


def test_parse_downloads_simple():
    """Test parsing a simple downloads structure."""
    verify_downloads.checksums.clear()
    section = {
        'version': '2026.01.0',
        'installer': {
            'url': 'https://download.example.com/installer-2026.01.0.deb',
            'sha256': 'abc123'
        }
    }
    verify_downloads.parse_downloads(section)
    assert 'https://download.example.com/installer-2026.01.0.deb' in verify_downloads.checksums
    assert verify_downloads.checksums['https://download.example.com/installer-2026.01.0.deb'] == 'abc123'


def test_parse_downloads_nested():
    """Test parsing nested downloads structure."""
    verify_downloads.checksums.clear()
    section = {
        'ubuntu': {
            'jammy': {
                'url': 'https://download.example.com/ubuntu-jammy.deb',
                'sha256': 'def456'
            }
        }
    }
    verify_downloads.parse_downloads(section)
    assert 'https://download.example.com/ubuntu-jammy.deb' in verify_downloads.checksums


def test_load_page():
    """Test loading a page and extracting URLs."""
    verify_downloads.all_urls.clear()
    html = '''
    <html>
        <a href="https://download.posit.co/rstudio/installer.deb">Download</a>
        <a href="https://download.posit.co/rstudio/installer.rpm">Download</a>
    </html>
    '''
    mock_response = MagicMock()
    mock_response.read.return_value = html.encode()
    mock_response.__enter__ = MagicMock(return_value=mock_response)
    mock_response.__exit__ = MagicMock(return_value=False)

    with patch('verify_downloads.urlopen', return_value=mock_response):
        verify_downloads.load_page('https://example.com')

    assert len(verify_downloads.all_urls) == 2
    assert 'https://download.posit.co/rstudio/installer.deb' in verify_downloads.all_urls


def test_verify_url_success():
    """Test successful URL verification."""
    verify_downloads.checksums.clear()
    verify_downloads.verification_results.clear()

    test_data = b'test file content'
    expected_sha = hashlib.sha256(test_data).hexdigest()
    test_url = 'https://download.example.com/test.deb'

    verify_downloads.checksums[test_url] = expected_sha

    mock_response = MagicMock()
    mock_response.read.return_value = test_data
    mock_response.__enter__ = MagicMock(return_value=mock_response)
    mock_response.__exit__ = MagicMock(return_value=False)

    with patch('verify_downloads.urlopen', return_value=mock_response):
        success, error = verify_downloads.verify_url(test_url, 0)

    assert success is True
    assert error is None
    assert len(verify_downloads.verification_results) == 1
    assert verify_downloads.verification_results[0]['success'] is True


def test_verify_url_checksum_mismatch():
    """Test URL verification with checksum mismatch."""
    verify_downloads.checksums.clear()
    verify_downloads.verification_results.clear()

    test_data = b'test file content'
    test_url = 'https://download.example.com/test.deb'

    verify_downloads.checksums[test_url] = 'wrong_checksum'

    mock_response = MagicMock()
    mock_response.read.return_value = test_data
    mock_response.__enter__ = MagicMock(return_value=mock_response)
    mock_response.__exit__ = MagicMock(return_value=False)

    with patch('verify_downloads.urlopen', return_value=mock_response):
        success, error = verify_downloads.verify_url(test_url, 0)

    assert success is False
    assert error is not None and 'SHA256 mismatch' in error
    assert len(verify_downloads.verification_results) == 1
    assert verify_downloads.verification_results[0]['success'] is False


def test_verify_url_not_in_checksums():
    """Test URL verification when URL is not in checksums."""
    verify_downloads.checksums.clear()
    verify_downloads.verification_results.clear()

    test_url = 'https://download.example.com/unknown.deb'

    success, error = verify_downloads.verify_url(test_url, 0)

    assert success is False
    assert error is not None and 'not found in downloads.json' in error


def test_write_github_summary_success():
    """Test writing GitHub summary for successful verification."""
    verify_downloads.verification_results = [
        {'url': 'https://example.com/1.deb', 'success': True, 'error': None, 'sha256': 'abc'},
        {'url': 'https://example.com/2.deb', 'success': True, 'error': None, 'sha256': 'def'},
    ]

    m = mock_open()
    with patch.dict('os.environ', {'GITHUB_STEP_SUMMARY': '/tmp/summary.md'}):
        with patch('builtins.open', m):
            verify_downloads.write_github_summary('2026.01.0+392', '2026.01.0+392.pro5')

    handle = m()
    written_content = ''.join([str(call.args[0]) for call in handle.write.call_args_list])
    assert '# Download Verification' in written_content
    assert '✅ All Downloads Verified' in written_content
    assert '2026.01.0+392' in written_content


def test_write_github_summary_failure():
    """Test writing GitHub summary for failed verification."""
    verify_downloads.verification_results = [
        {'url': 'https://example.com/1.deb', 'success': True, 'error': None, 'sha256': 'abc'},
        {'url': 'https://example.com/2.deb', 'success': False, 'error': 'SHA256 mismatch', 'sha256': 'bad'},
    ]

    m = mock_open()
    with patch.dict('os.environ', {'GITHUB_STEP_SUMMARY': '/tmp/summary.md'}):
        with patch('builtins.open', m):
            verify_downloads.write_github_summary()

    handle = m()
    written_content = ''.join([str(call.args[0]) for call in handle.write.call_args_list])
    assert '# Download Verification' in written_content
    assert '❌ Verification Failed' in written_content
    assert 'SHA256 mismatch' in written_content


if __name__ == "__main__":
    pytest.main([__file__, "-v"])
