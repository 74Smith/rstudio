#!/usr/bin/env python3
"""
Verify that published docs pages have been updated with the new release version.

This script checks that documentation pages contain the expected release version
in their navigation elements.
"""
import argparse
import sys
from urllib.request import urlopen, Request
from urllib.error import URLError, HTTPError
from html.parser import HTMLParser
from pathlib import Path

# Add parent directory to path to import version_utils
sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from version_utils import parse_pro_version


# URLs to verify
DOCS_URLS = {
    "RStudio IDE User Guide": "https://docs.posit.co/ide/user/",
    "Posit Workbench User Guide": "https://docs.posit.co/ide/server-pro/user/",
    "Posit Workbench Admin Guide": "https://docs.posit.co/ide/server-pro/admin/",
    "Licenses Guide": "https://docs.posit.co/ide/server-pro/licenses/",
}


class NavLinkExtractor(HTMLParser):
    """HTML parser to extract text from <a> elements inside <nav> inside <header>."""

    def __init__(self):
        super().__init__()
        self.in_header = False
        self.in_nav = False
        self.in_anchor = False
        self.link_texts = []
        self.current_text = []

    def handle_starttag(self, tag, attrs):
        if tag == 'header':
            self.in_header = True
        elif tag == 'nav' and self.in_header:
            self.in_nav = True
        elif tag == 'a' and self.in_nav:
            self.in_anchor = True
            self.current_text = []

    def handle_endtag(self, tag):
        if tag == 'header':
            self.in_header = False
        elif tag == 'nav':
            self.in_nav = False
        elif tag == 'a' and self.in_anchor:
            self.in_anchor = False
            # Store the accumulated text for this link
            if self.current_text:
                link_text = ' '.join(self.current_text)
                self.link_texts.append(link_text)

    def handle_data(self, data):
        if self.in_anchor:
            text = data.strip()
            if text:
                self.current_text.append(text)

    def get_all_link_texts(self) -> list[str]:
        """Get all link texts as a list."""
        return self.link_texts


def fetch_page(url: str) -> str:
    """
    Fetch a documentation page.

    Args:
        url: The URL to fetch

    Returns:
        HTML content as string

    Raises:
        Exception if fetch fails
    """
    try:
        request = Request(url, headers={'User-Agent': 'RStudio-Release-Verification/1.0'})
        with urlopen(request, timeout=30) as response:
            return response.read().decode('utf-8')
    except HTTPError as e:
        raise Exception(f"HTTP error fetching {url}: {e.code} {e.reason}")
    except URLError as e:
        raise Exception(f"URL error fetching {url}: {e.reason}")
    except Exception as e:
        raise Exception(f"Unexpected error fetching {url}: {e}")


def extract_nav_links(html_content: str) -> list[str]:
    """
    Extract text from <a> elements inside <nav> inside <header>.

    Args:
        html_content: HTML content to parse

    Returns:
        List of link texts
    """
    parser = NavLinkExtractor()
    parser.feed(html_content)
    return parser.get_all_link_texts()


def verify_page(url: str, label: str, expected_text: str) -> bool:
    """
    Verify that a documentation page contains the expected release text.

    Args:
        url: The URL to verify
        label: Human-readable label for this page
        expected_text: The expected text to find (e.g., "Release 2026.01.0")

    Returns:
        True if page contains expected text, False otherwise
    """
    try:
        print(f"Checking {label}...")
        print(f"  URL: {url}")

        # Fetch the page
        html_content = fetch_page(url)

        # Extract link texts from header nav
        link_texts = extract_nav_links(html_content)

        if not link_texts:
            print(f"  ✗ No links found in header navigation")
            return False

        # Check if any link contains the expected text
        for link_text in link_texts:
            if expected_text in link_text:
                print(f"  ✓ Found '{expected_text}' in navigation link: '{link_text}'")
                return True

        print(f"  ✗ Expected text '{expected_text}' not found in any navigation links")
        print(f"    Found {len(link_texts)} link(s): {', '.join(link_texts[:5])}...")
        return False

    except Exception as e:
        print(f"  ✗ Error: {e}")
        return False


def verify_docs_updated(pro_version: str) -> bool:
    """
    Verify that all documentation pages have been updated.

    Args:
        pro_version: Expected pro version (e.g., 2026.01.0+392.pro5)

    Returns:
        True if all pages verified successfully, False otherwise
    """
    print("=" * 80)
    print("Verifying Documentation Pages")
    print("=" * 80)
    print(f"Pro version: {pro_version}")
    print()

    try:
        # Parse pro version to get short version
        version_info = parse_pro_version(pro_version)
        short_version = version_info.short_version
        expected_text = f"Release {short_version}"

        print(f"Looking for: '{expected_text}'")
        print()

        # Verify each page and collect results
        results = {}
        for label, url in DOCS_URLS.items():
            results[label] = verify_page(url, label, expected_text)
            print()

        # Count successes and failures
        successes = sum(1 for v in results.values() if v)
        failures = len(results) - successes

        # Write summary
        import os
        github_step_summary = os.getenv('GITHUB_STEP_SUMMARY')
        if github_step_summary:
            with open(github_step_summary, 'a') as f:
                f.write("# Documentation Pages Verification\n\n")
                f.write(f"**Version**: {short_version} (looking for \"Release {short_version}\")\n\n")
                f.write("## Page Check Results\n\n")
                f.write("| Page | URL | Status |\n")
                f.write("|------|-----|--------|\n")

                for label, url in DOCS_URLS.items():
                    icon = "✅" if results[label] else "❌"
                    f.write(f"| {label} | [{url}]({url}) | {icon} |\n")

                f.write("\n")
                f.write(f"**Total**: {len(results)} pages  \n")
                f.write(f"**Passed**: {successes}  \n")
                f.write(f"**Failed**: {failures}  \n\n")

                if failures == 0:
                    f.write("## ✅ All Pages Updated\n\n")
                    f.write("All documentation pages contain the expected release version.\n")
                else:
                    f.write("## ❌ Some Pages Not Updated\n\n")
                    f.write("The following pages do not contain the expected release version:\n\n")
                    for label, valid in results.items():
                        if not valid:
                            f.write(f"- {label}\n")

        print("=" * 80)
        if failures == 0:
            print(f"✓ All {len(DOCS_URLS)} documentation page(s) verified successfully!")
            print("=" * 80)
            return True
        else:
            print("✗ Some documentation pages failed verification!")
            print("=" * 80)
            return False

    except Exception as e:
        print(f"✗ Error during verification: {e}")
        print("=" * 80)

        # Write error summary
        import os
        github_step_summary = os.getenv('GITHUB_STEP_SUMMARY')
        if github_step_summary:
            with open(github_step_summary, 'a') as f:
                f.write("# Documentation Pages Verification\n\n")
                f.write(f"**Version**: {pro_version}\n\n")
                f.write("## ❌ Error\n\n")
                f.write(f"Failed to verify documentation pages:\n\n")
                f.write(f"```\n{e}\n```\n")

        return False


def main():
    parser = argparse.ArgumentParser(
        description="Verify documentation pages have been updated with release version"
    )
    parser.add_argument(
        "--pro-version",
        required=True,
        help="Expected pro version (e.g., 2026.01.0+392.pro5)"
    )

    args = parser.parse_args()

    success = verify_docs_updated(args.pro_version)

    if not success:
        sys.exit(1)


if __name__ == "__main__":
    main()
