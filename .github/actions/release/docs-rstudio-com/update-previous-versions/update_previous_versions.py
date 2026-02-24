#!/usr/bin/env python3
import argparse
import sys
from pathlib import Path

# Add parent directory to path for imports when running as a script
sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from version_utils import parse_pro_version

# Constants
TARGET_DIR = 'docs-repo'
FILE_PATH = 'supported-versions/rstudio.md'
MARKER = '<!-- Do not delete this comment: Automation Scripts add release info below here -->\n'

VERSION_TEMPLATE = """
### {short_version}

:::{{.callout-note}}
## Documentation
- [RStudio Desktop Pro Admin Guide](https://docs.posit.co/ide/desktop-pro/{short_version}/)
- [Posit Workbench Documentation](https://docs.posit.co/ide/server-pro/{short_version}/)
- [IDE - User Guide](https://docs.posit.co/ide/user/{short_version}/)
- [Release Notes](https://docs.posit.co/ide/news/#rstudio-{short_version})
:::

:::{{.callout-note appearance="simple" collapse="true"}}
## Installers
- [Installers](https://dailies.rstudio.com/version/{full_version}/)
:::
"""


def insert_after_marker(content: str, marker: str, to_insert: str) -> str:
    if marker not in content:
        raise ValueError(f"Marker not found in file: {marker.strip()}")

    parts = content.split(marker, 1)
    return parts[0] + marker + to_insert + parts[1]


def main():
    parser = argparse.ArgumentParser(
        description='Update supported-versions/rstudio.md with new version section'
    )
    parser.add_argument(
        '--pro-version',
        required=True,
        help='RStudio Pro version (format: YYYY.MM.P+BBB.proN, e.g., 2026.01.0+392.pro5)'
    )

    args = parser.parse_args()

    path = Path(TARGET_DIR) / FILE_PATH
    if not path.exists():
        print(f"Error: File not found: {path}")
        return 1

    # Parse version
    try:
        version_info = parse_pro_version(args.pro_version)
    except ValueError as e:
        print(f"Error: {e}")
        return 1

    # Read file
    with open(path, 'r') as f:
        content = f.read()

    # Generate new section
    new_section = VERSION_TEMPLATE.format(
        short_version=version_info.short_version,
        full_version=version_info.full_version
    )

    # Check if version already exists (idempotency)
    version_heading = f"### {version_info.short_version}"
    if version_heading in content:
        print(f"Version {version_info.short_version} already exists in {FILE_PATH}, skipping")
        return 0

    # Insert after marker
    try:
        updated_content = insert_after_marker(content, MARKER, new_section)
    except ValueError as e:
        print(f"Error: {e}")
        return 1

    # Write back
    with open(path, 'w') as f:
        f.write(updated_content)

    print(f"Updated {FILE_PATH}")
    print(f"  Added version section: {version_info.short_version}")
    print(f"  Documentation links: {version_info.short_version}")
    print(f"  Installer link: {version_info.full_version}")

    return 0


if __name__ == '__main__':
    sys.exit(main())
