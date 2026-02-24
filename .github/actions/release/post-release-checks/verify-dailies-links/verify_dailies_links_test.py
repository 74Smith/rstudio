#!/usr/bin/env python3
"""
Tests for verify_dailies_links.py
"""
import pytest
from unittest.mock import patch, MagicMock
from verify_dailies_links import (
    verify_dailies_links,
    extract_download_urls,
    verify_download_url
)


SAMPLE_HTML = """
<!DOCTYPE html>
<html>
<head><title>Dailies Links</title></head>
<body>
<h1>Download Links</h1>
<ul>
    <li><a href="https://rstudio.org/download/latest/stable/desktop/windows/RStudio-2026.01.0-392.exe">Windows Desktop</a></li>
    <li><a href="https://rstudio.org/download/latest/stable/desktop/mac/RStudio-2026.01.0-392.dmg">Mac Desktop</a></li>
    <li><a href="https://rstudio.org/download/latest/daily/server/rhel9/rstudio-server.rpm">RHEL9 Server</a></li>
    <li><a href="https://example.com/other-link">Other Link</a></li>
</ul>
</body>
</html>
"""


def test_extract_download_urls():
    """Test extracting download URLs from HTML content."""
    urls = extract_download_urls(SAMPLE_HTML)

    assert len(urls) == 3
    assert all(url.startswith('https://rstudio.org/download/latest/') for url in urls)
    assert 'https://rstudio.org/download/latest/stable/desktop/windows/RStudio-2026.01.0-392.exe' in urls
    assert 'https://rstudio.org/download/latest/stable/desktop/mac/RStudio-2026.01.0-392.dmg' in urls
    assert 'https://rstudio.org/download/latest/daily/server/rhel9/rstudio-server.rpm' in urls


def test_extract_download_urls_no_matches():
    """Test extracting URLs when no download URLs are present."""
    html = '<html><body><a href="https://example.com">Test</a></body></html>'
    urls = extract_download_urls(html)

    assert len(urls) == 0


def test_verify_download_url_success():
    """Test verify_download_url with successful response."""
    mock_response = MagicMock()
    mock_response.status = 200
    mock_response.headers = {
        'Content-Length': '100000',
        'Content-Type': 'application/octet-stream'
    }
    mock_response.__enter__ = MagicMock(return_value=mock_response)
    mock_response.__exit__ = MagicMock(return_value=None)

    with patch('verify_dailies_links.urlopen', return_value=mock_response):
        result = verify_download_url('https://rstudio.org/download/latest/stable/test.exe')

    assert result.success is True


def test_verify_download_url_bad_status():
    """Test verify_download_url with non-200 status."""
    mock_response = MagicMock()
    mock_response.status = 404
    mock_response.headers = {}
    mock_response.__enter__ = MagicMock(return_value=mock_response)
    mock_response.__exit__ = MagicMock(return_value=None)

    with patch('verify_dailies_links.urlopen', return_value=mock_response):
        result = verify_download_url('https://rstudio.org/download/latest/stable/test.exe')

    assert result.success is False


def test_verify_download_url_no_content_length():
    """Test verify_download_url when Content-Length header is missing."""
    mock_response = MagicMock()
    mock_response.status = 200
    mock_response.headers = {}
    mock_response.__enter__ = MagicMock(return_value=mock_response)
    mock_response.__exit__ = MagicMock(return_value=None)

    with patch('verify_dailies_links.urlopen', return_value=mock_response):
        result = verify_download_url('https://rstudio.org/download/latest/stable/test.exe')

    assert result.success is False


def test_verify_dailies_links_success():
    """Test verify_dailies_links with successful verification."""
    mock_response = MagicMock()
    mock_response.status = 200
    mock_response.headers = {
        'Content-Length': '100000',
        'Content-Type': 'application/octet-stream'
    }
    mock_response.__enter__ = MagicMock(return_value=mock_response)
    mock_response.__exit__ = MagicMock(return_value=None)

    with patch('verify_dailies_links.fetch_dailies_page', return_value=SAMPLE_HTML):
        with patch('verify_dailies_links.urlopen', return_value=mock_response):
            result = verify_dailies_links()

    assert result is True


def test_verify_dailies_links_no_urls():
    """Test verify_dailies_links when no download URLs are found."""
    html = '<html><body><p>No links here</p></body></html>'

    with patch('verify_dailies_links.fetch_dailies_page', return_value=html):
        result = verify_dailies_links()

    assert result is False


def test_verify_dailies_links_some_fail():
    """Test verify_dailies_links when some URLs fail verification."""
    call_count = [0]

    def mock_urlopen():
        call_count[0] += 1
        mock_response = MagicMock()
        # First call succeeds, second fails
        if call_count[0] == 1:
            mock_response.status = 200
            mock_response.headers = {'Content-Length': '100000'}
        else:
            mock_response.status = 404
            mock_response.headers = {}
        mock_response.__enter__ = MagicMock(return_value=mock_response)
        mock_response.__exit__ = MagicMock(return_value=None)
        return mock_response

    with patch('verify_dailies_links.fetch_dailies_page', return_value=SAMPLE_HTML):
        with patch('verify_dailies_links.urlopen', side_effect=mock_urlopen):
            result = verify_dailies_links()

    assert result is False


def test_fetch_dailies_page_failure():
    """Test verify_dailies_links when fetch fails."""
    with patch('verify_dailies_links.fetch_dailies_page', side_effect=Exception("Network error")):
        result = verify_dailies_links()

    assert result is False


if __name__ == "__main__":
    pytest.main([__file__, "-v"])
