#!/usr/bin/env python3
"""
Verify that dailies links are working and can begin downloads.

This script fetches the dailies.rstudio.com/links/ page, extracts download
URLs, and verifies that each URL can begin a file download by checking
response headers.
"""
import re
import sys
from urllib.request import urlopen, Request
from urllib.error import URLError, HTTPError
from html.parser import HTMLParser
from typing import List, Set, Optional
from dataclasses import dataclass


DAILIES_LINKS_URL = 'https://dailies.rstudio.com/links/'
DOWNLOAD_URL_PATTERN = r'https://rstudio\.org/download/latest/(?:stable|daily)/[^\s"\'>]+'


@dataclass
class VerificationResult:
    """Result of verifying a URL."""
    url: str
    success: bool
    status: Optional[int] = None
    error: Optional[str] = None


class LinkExtractor(HTMLParser):
    """HTML parser to extract links from anchor tags."""

    def __init__(self):
        super().__init__()
        self.links: Set[str] = set()

    def handle_starttag(self, tag, attrs):
        if tag == 'a':
            for attr, value in attrs:
                if attr == 'href' and value:
                    self.links.add(value)


def fetch_dailies_page() -> str:
    """
    Fetch the dailies links page.

    Returns:
        HTML content as string

    Raises:
        Exception if fetch fails
    """
    try:
        print(f"Fetching {DAILIES_LINKS_URL}...")
        request = Request(DAILIES_LINKS_URL, headers={'User-Agent': 'RStudio-Release-Verification/1.0'})
        with urlopen(request, timeout=30) as response:
            return response.read().decode('utf-8')
    except HTTPError as e:
        raise Exception(f"HTTP error fetching dailies page: {e.code} {e.reason}")
    except URLError as e:
        raise Exception(f"URL error fetching dailies page: {e.reason}")
    except Exception as e:
        raise Exception(f"Unexpected error fetching dailies page: {e}")


def extract_download_urls(html_content: str) -> List[str]:
    """
    Extract download URLs from HTML content.

    Args:
        html_content: HTML content to parse

    Returns:
        List of download URLs matching the pattern
    """
    # Extract all links from anchor tags
    parser = LinkExtractor()
    parser.feed(html_content)

    # Filter for download URLs matching our pattern
    pattern = re.compile(DOWNLOAD_URL_PATTERN)
    download_urls = [url for url in parser.links if pattern.match(url)]

    return sorted(download_urls)


def verify_download_url(url: str) -> VerificationResult:
    """
    Verify that a URL can begin a download by checking response headers.

    Args:
        url: The URL to verify

    Returns:
        VerificationResult with status and error information
    """
    try:
        # Use HEAD request to check without downloading the file
        request = Request(url, method='HEAD', headers={'User-Agent': 'RStudio-Release-Verification/1.0'})
        with urlopen(request, timeout=30) as response:
            status = response.status
            headers = response.headers

            # Check for successful response
            if status != 200:
                print(f"  ✗ Status {status} (expected 200)")
                return VerificationResult(url=url, success=False, status=status, error=f"HTTP {status}")

            # Check for Content-Length header (indicates downloadable file)
            content_length = headers.get('Content-Length')
            if not content_length:
                print(f"  ✗ No Content-Length header")
                return VerificationResult(url=url, success=False, status=status, error="No Content-Length header")

            # Check for appropriate content type (optional, but good to check)
            content_type = headers.get('Content-Type', '')

            print(f"  ✓ Status 200, Size: {int(content_length):,} bytes, Type: {content_type}")
            return VerificationResult(url=url, success=True, status=200)

    except HTTPError as e:
        print(f"  ✗ HTTP error: {e.code} {e.reason}")
        return VerificationResult(url=url, success=False, status=e.code, error=f"HTTP {e.code}: {e.reason}")
    except URLError as e:
        print(f"  ✗ URL error: {e.reason}")
        return VerificationResult(url=url, success=False, error=f"URL error: {e.reason}")
    except Exception as e:
        print(f"  ✗ Error: {e}")
        return VerificationResult(url=url, success=False, error=str(e))


def generate_markdown_summary(results: List[VerificationResult]) -> str:
    """
    Generate a markdown summary of verification results.

    Args:
        results: List of verification results

    Returns:
        Markdown formatted summary string
    """
    failures = [r for r in results if not r.success]
    successes = sum(1 for r in results if r.success)

    md = "# Dailies Links Verification\n\n"
    md += f"**Total URLs**: {len(results)}  \n"
    md += f"**Successful**: {successes}  \n"
    md += f"**Failed**: {len(failures)}  \n\n"

    if failures:
        md += "## Failed URLs\n\n"
        md += "| URL | Status | Error |\n"
        md += "|-----|--------|-------|\n"

        for result in failures:
            url = result.url
            status = str(result.status) if result.status else "N/A"
            error = result.error or "Unknown"

            # Escape pipe characters in the error message
            error = error.replace("|", "\\|")

            md += f"| {url} | {status} | {error} |\n"

        md += "\n"
    else:
        md += "## ✅ All URLs verified successfully!\n\n"

    return md


def verify_dailies_links() -> bool:
    """
    Verify that dailies links are working.

    Returns:
        True if all links verified successfully, False otherwise
    """
    print("=" * 80)
    print("Verifying Dailies Links")
    print("=" * 80)
    print()

    try:
        # Fetch the dailies page
        html_content = fetch_dailies_page()
        print("✓ Successfully fetched dailies page")
        print()

        # Extract download URLs
        download_urls = extract_download_urls(html_content)

        if not download_urls:
            print("✗ No download URLs found on dailies page!")
            print("=" * 80)
            return False

        print(f"Found {len(download_urls)} download URL(s)")
        print()

        # Verify each URL and collect results
        results: List[VerificationResult] = []
        for i, url in enumerate(download_urls, 1):
            print(f"[{i}/{len(download_urls)}] Checking {url}...")
            result = verify_download_url(url)
            results.append(result)
            print()

        # Count successes and failures
        successes = sum(1 for r in results if r.success)
        failures = len(results) - successes

        # Generate and write markdown summary
        markdown = generate_markdown_summary(results)

        # Write to GitHub step summary if available
        import os
        github_step_summary = os.getenv('GITHUB_STEP_SUMMARY')
        if github_step_summary:
            with open(github_step_summary, 'a') as f:
                f.write(markdown)

        print("=" * 80)
        if failures == 0:
            print(f"✓ All {len(download_urls)} download URL(s) verified successfully!")
            print("=" * 80)
            return True
        else:
            print(f"✗ {failures} of {len(download_urls)} download URL(s) failed verification!")
            print("=" * 80)

            # Print failures to console
            print()
            print("Failed URLs:")
            for result in [r for r in results if not r.success]:
                status = f"HTTP {result.status}" if result.status else "N/A"
                print(f"  - {result.url}: {status} - {result.error or 'Unknown'}")
            print()

            return False

    except Exception as e:
        print(f"✗ Error during verification: {e}")
        print("=" * 80)
        return False


def main():
    success = verify_dailies_links()

    if not success:
        sys.exit(1)


if __name__ == "__main__":
    main()
