#!/usr/bin/env python
"""Verifies that the downloads of a new release all work and have the right checksums."""

from urllib.request import urlopen
import re
import json
import hashlib
import sys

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
    """Downloads a file and verifies its SHA256."""
    print(f'[{index}] Downloading {url}...')
    if url not in checksums:
        raise KeyError(f'{url} not found in downloads.json')
    with urlopen(url) as response:
        data = response.read()
        sha = hashlib.sha256(data).hexdigest()
        ok = 'OK' if sha == checksums[url] else 'BAD'
        print(f'\tSHA256: {BOLD}{sha[:8]}{UNBOLD}{sha[8:]} [{ok}]')
        if sha != checksums[url]:
            raise ValueError(f'SHA256 mismatch: expected {checksums[url]}')


def verify_urls(urls):
    """Downloads each URL and verifies its SHA256."""
    urls = sorted(urls)
    index = 0

    if '--skip' in sys.argv:
        skip_arg = sys.argv.index('--skip')
        index = int(sys.argv[skip_arg + 1])

    for url in urls[index:]:
        verify_url(url, index)
        index += 1


if '--help' in sys.argv:
    print(f'Usage: {sys.argv[0]} [--skip n]')
    print('')
    print('\t--skip\tSkips the first n URLs')
    sys.exit(0)

load_checksums()
for page in pages:
    load_page(page)
verify_urls(all_urls)
