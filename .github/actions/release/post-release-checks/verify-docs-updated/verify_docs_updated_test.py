#!/usr/bin/env python3
"""
Tests for verify_docs_updated.py
"""
import pytest
from unittest.mock import patch
from verify_docs_updated import (
    verify_docs_updated,
    extract_nav_links,
    verify_page
)


SAMPLE_HTML_WITH_VERSION = """
<!DOCTYPE html>
<html>
<head><title>Documentation</title></head>
<body>
<header>
    <nav>
        <a href="/">Home</a>
        <a href="/releases/">Release 2026.01.0</a>
        <a href="/docs/">Documentation</a>
    </nav>
</header>
<main>
    <p>Content here</p>
</main>
</body>
</html>
"""

SAMPLE_HTML_WITHOUT_VERSION = """
<!DOCTYPE html>
<html>
<head><title>Documentation</title></head>
<body>
<header>
    <nav>
        <a href="/">Home</a>
        <a href="/releases/">Release 2025.12.0</a>
        <a href="/docs/">Documentation</a>
    </nav>
</header>
<main>
    <p>Content here</p>
</main>
</body>
</html>
"""

SAMPLE_HTML_NO_NAV = """
<!DOCTYPE html>
<html>
<head><title>Documentation</title></head>
<body>
<header>
    <div>Some header content</div>
</header>
<main>
    <p>Content here</p>
</main>
</body>
</html>
"""


def test_extract_nav_links_success():
    """Test extracting nav links from HTML with proper structure."""
    links = extract_nav_links(SAMPLE_HTML_WITH_VERSION)

    assert len(links) == 3
    assert 'Home' in links
    assert 'Release 2026.01.0' in links
    assert 'Documentation' in links


def test_extract_nav_links_no_nav():
    """Test extracting links when no nav element exists."""
    links = extract_nav_links(SAMPLE_HTML_NO_NAV)

    assert len(links) == 0


def test_extract_nav_links_nav_outside_header():
    """Test that nav outside header is ignored."""
    html = """
    <html>
    <body>
        <header>
            <div>Header</div>
        </header>
        <nav>
            <a href="/">Should be ignored</a>
        </nav>
    </body>
    </html>
    """
    links = extract_nav_links(html)

    assert len(links) == 0


def test_verify_page_success():
    """Test verify_page with matching version."""
    with patch('verify_docs_updated.fetch_page', return_value=SAMPLE_HTML_WITH_VERSION):
        result = verify_page(
            'https://docs.posit.co/test/',
            'Test Page',
            'Release 2026.01.0'
        )

    assert result is True


def test_verify_page_version_mismatch():
    """Test verify_page with non-matching version."""
    with patch('verify_docs_updated.fetch_page', return_value=SAMPLE_HTML_WITHOUT_VERSION):
        result = verify_page(
            'https://docs.posit.co/test/',
            'Test Page',
            'Release 2026.01.0'
        )

    assert result is False


def test_verify_page_no_nav():
    """Test verify_page when no nav element exists."""
    with patch('verify_docs_updated.fetch_page', return_value=SAMPLE_HTML_NO_NAV):
        result = verify_page(
            'https://docs.posit.co/test/',
            'Test Page',
            'Release 2026.01.0'
        )

    assert result is False


def test_verify_page_fetch_error():
    """Test verify_page when fetch fails."""
    with patch('verify_docs_updated.fetch_page', side_effect=Exception("Network error")):
        result = verify_page(
            'https://docs.posit.co/test/',
            'Test Page',
            'Release 2026.01.0'
        )

    assert result is False


def test_verify_docs_updated_success():
    """Test verify_docs_updated with all pages passing."""
    with patch('verify_docs_updated.fetch_page', return_value=SAMPLE_HTML_WITH_VERSION):
        result = verify_docs_updated('2026.01.0+392.pro5')

    assert result is True


def test_verify_docs_updated_some_fail():
    """Test verify_docs_updated when some pages fail."""
    call_count = [0]

    def mock_fetch(_url):
        call_count[0] += 1
        # First call succeeds, rest fail
        if call_count[0] == 1:
            return SAMPLE_HTML_WITH_VERSION
        else:
            return SAMPLE_HTML_WITHOUT_VERSION

    with patch('verify_docs_updated.fetch_page', side_effect=mock_fetch):
        result = verify_docs_updated('2026.01.0+392.pro5')

    assert result is False


def test_verify_docs_updated_invalid_version():
    """Test verify_docs_updated with invalid version format."""
    result = verify_docs_updated('invalid-version')

    assert result is False


if __name__ == "__main__":
    pytest.main([__file__, "-v"])
