#!/usr/bin/env python3
"""
Verify downloads are working and have correct checksums after a release.

This script checks that all download URLs on various Posit pages are accessible
and have correct SHA256 checksums matching the downloads.json manifest.
"""
import argparse
import sys
import os
import re
import json
import hashlib
from urllib.request import urlopen


DOWNLOADS_JSON_URL = 'https://posit.co/wp-content/uploads/downloads.json'

WORKBENCH_INSTALL_URL = ''.join([
    'https://docs.posit.co/ide/server-pro/admin',
    '/getting_started/installation/installation.html',
])
SELINUX_INSTALL_URL = ''.join([
    'https://docs.posit.co/ide/server-pro/admin',
    '/access_and_security/selinux_configuration.html',
])
DESKTOP_DOWNLOAD_URL = 'https://posit.co/download/rstudio-desktop/'
DESKTOP_PRO_DOWNLOAD_URL = 'https://posit.co/download/rstudio-desktop-pro/'
SERVER_DOWNLOAD_URL = 'https://posit.co/download/rstudio-server/'

pages = [
    WORKBENCH_INSTALL_URL,
    SELINUX_INSTALL_URL,
    DESKTOP_DOWNLOAD_URL,
    DESKTOP_PRO_DOWNLOAD_URL,
    SERVER_DOWNLOAD_URL,
]

url_re = re.compile(r'''https://download[\w./-]+''')
version_re = re.compile(r'''-[0-9]+.pro[0-9]+-''')
all_urls = set()
checksums = {}
verification_results = []

BOLD = '\033[1m'
UNBOLD = '\033[0m'


def parse_downloads(section):
    """Given the JSON output of the downloads API, populates the global checksums object."""
    for k, v in section.items():
        if k == 'version':
            continue
        if isinstance(v, str):
            continue
        if 'url' not in v:
            parse_downloads(v)
            continue
        checksums[v['url']] = v['sha256']
        no_patch = version_re.sub('-', v['url'])
        checksums[no_patch] = v['sha256']


def load_checksums():
    """Loads downloads.json and populates the global checksums object."""
    print(f'Reading {DOWNLOADS_JSON_URL}')
    with urlopen(DOWNLOADS_JSON_URL) as response:
        data = response.read().decode()
        parse_downloads(json.loads(data))


def load_page(url):
    """Loads an HTML page and adds all download URLS on it to all_urls."""
    print(f'Reading {url}')
    with urlopen(url) as response:
        html = response.read().decode()
        urls = url_re.findall(html)
        all_urls.update(urls)


def verify_url(url, index):
    """Downloads a file and verifies its SHA256. Returns (success, error_msg)."""
    print(f'[{index}] Downloading {url}...')

    try:
        if url not in checksums:
            error_msg = f'{url} not found in downloads.json'
            print(f'\t✗ {error_msg}')
            verification_results.append({
                'url': url,
                'success': False,
                'error': error_msg,
                'sha256': None
            })
            return False, error_msg

        with urlopen(url) as response:
            data = response.read()
            sha = hashlib.sha256(data).hexdigest()
            ok = 'OK' if sha == checksums[url] else 'BAD'
            print(f'\tSHA256: {BOLD}{sha[:8]}{UNBOLD}{sha[8:]} [{ok}]')

            if sha != checksums[url]:
                error_msg = f'SHA256 mismatch: expected {checksums[url]}, got {sha}'
                verification_results.append({
                    'url': url,
                    'success': False,
                    'error': error_msg,
                    'sha256': sha
                })
                return False, error_msg
            else:
                verification_results.append({
                    'url': url,
                    'success': True,
                    'error': None,
                    'sha256': sha
                })
                return True, None

    except Exception as e:
        error_msg = f'Error downloading or verifying: {str(e)}'
        print(f'\t✗ {error_msg}')
        verification_results.append({
            'url': url,
            'success': False,
            'error': error_msg,
            'sha256': None
        })
        return False, error_msg


def verify_urls(urls, skip=0):
    """Downloads each URL and verifies its SHA256. Returns True if all pass."""
    urls = sorted(urls)
    index = skip

    all_passed = True
    for url in urls[index:]:
        success, _ = verify_url(url, index)
        if not success:
            all_passed = False
        index += 1

    return all_passed


def write_github_summary(os_version=None, pro_version=None):
    """Write verification results to GitHub Step Summary if available."""
    github_step_summary = os.getenv('GITHUB_STEP_SUMMARY')
    if not github_step_summary:
        return

    total_urls = len(verification_results)
    successes = sum(1 for r in verification_results if r['success'])
    failures = total_urls - successes

    with open(github_step_summary, 'a') as f:
        f.write("# Download Verification\n\n")

        if os_version and pro_version:
            f.write(f"**Version**: {os_version} / {pro_version}\n\n")

        f.write(f"**Total URLs checked**: {total_urls}  \n")
        f.write(f"**Passed**: {successes}  \n")
        f.write(f"**Failed**: {failures}  \n\n")

        if failures == 0:
            f.write("## ✅ All Downloads Verified\n\n")
            f.write("All download URLs were successfully verified:\n")
            f.write("- Downloads are accessible\n")
            f.write("- SHA256 checksums match expected values\n\n")
        else:
            f.write("## ❌ Verification Failed\n\n")
            f.write(f"{failures} download(s) failed verification:\n\n")

            f.write("| URL | Error |\n")
            f.write("|-----|-------|\n")
            for result in verification_results:
                if not result['success']:
                    url = result['url']
                    error = result['error']
                    url_display = url if len(url) <= 60 else url[:57] + "..."
                    error_display = error if len(error) <= 100 else error[:97] + "..."
                    f.write(f"| `{url_display}` | {error_display} |\n")
            f.write("\n")

        f.write("<details>\n")
        f.write("<summary>All Checked URLs</summary>\n\n")
        f.write("| # | URL | Status |\n")
        f.write("|---|-----|--------|\n")
        for i, result in enumerate(verification_results):
            icon = "✅" if result['success'] else "❌"
            url = result['url']
            url_display = url if len(url) <= 80 else url[:77] + "..."
            f.write(f"| {i} | `{url_display}` | {icon} |\n")
        f.write("\n</details>\n")


def main():
    parser = argparse.ArgumentParser(
        description="Verify downloads for a release"
    )
    parser.add_argument(
        "--os-version",
        help="OS version (e.g., 2026.01.0+392) - for informational purposes"
    )
    parser.add_argument(
        "--pro-version",
        help="Pro version (e.g., 2026.01.0+392.pro5) - for informational purposes"
    )
    parser.add_argument(
        "--skip",
        type=int,
        default=0,
        help="Skip the first N URLs (for resuming after failures)"
    )

    args = parser.parse_args()

    print("=" * 80)
    print("Download Verification")
    if args.os_version and args.pro_version:
        print(f"Version: {args.os_version} / {args.pro_version}")
    print("=" * 80)

    load_checksums()
    for page in pages:
        load_page(page)

    print(f'\nFound {len(all_urls)} download URLs to verify')
    print("=" * 80)
    print()

    all_passed = verify_urls(all_urls, skip=args.skip)

    print()
    print("=" * 80)
    if all_passed:
        print(f"✓ All {len(all_urls)} download(s) verified successfully!")
    else:
        failures = sum(1 for r in verification_results if not r['success'])
        print(f"✗ {failures} download(s) failed verification!")
    print("=" * 80)

    write_github_summary(args.os_version, args.pro_version)

    sys.exit(0 if all_passed else 1)


if __name__ == "__main__":
    main()
