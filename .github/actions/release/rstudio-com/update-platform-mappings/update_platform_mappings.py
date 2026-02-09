#!/usr/bin/env python3
"""Update platform mappings in downloads_helper.rb and downloads.json.erb."""
import argparse
import re
import sys
from pathlib import Path
from typing import Dict, Set, Tuple

# Constants - must match workflow checkout path
REPO_PATH = 'rstudio-com-repo'
DOWNLOADS_HELPER_PATH = 'lib/downloads_helper.rb'
DOWNLOADS_JSON_PATH = 'template/downloads.json.erb'

# Add parent directories for binaries module import
sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from binaries.binaries_config import load_binaries_config_for_branch


def get_platforms_from_binaries(branch_name: str) -> Dict[str, Set[str]]:
    """Extract platform names from binaries config based on rstudio_com targets."""
    config = load_binaries_config_for_branch(branch_name)

    desktop_platforms = set()
    server_platforms = set()

    for file_config in config.files:
        if not file_config.rstudio_com:
            continue

        for target in file_config.rstudio_com.targets:
            if target not in config.platform_metadata:
                continue

            metadata = config.platform_metadata[target]
            if metadata.category == 'desktop':
                desktop_platforms.add(target)
            elif metadata.category == 'server':
                server_platforms.add(target)

    return {
        'desktop': desktop_platforms,
        'server': server_platforms
    }


def extract_existing_platforms(ruby_content: str) -> Tuple[Dict[str, int], Dict[str, str], int]:
    """
    Extract existing platforms from downloads_helper.rb.

    Returns:
        - Dictionary mapping platform names to their index numbers
        - Dictionary mapping platform names to their display names
        - Maximum index number found
    """
    platforms = {}
    display_names = {}
    max_index = -1

    # Pattern to match Platform.new(index, 'name', 'display_name')
    pattern = r'Platform\.new\((\d+),\s*["\']([^"\']+)["\']\s*,\s*["\']([^"\']+)["\']\)'

    for match in re.finditer(pattern, ruby_content):
        index = int(match.group(1))
        name = match.group(2)
        display_name = match.group(3)

        platforms[name] = index
        display_names[name] = display_name
        max_index = max(max_index, index)

    return platforms, display_names, max_index


def update_downloads_helper(branch_name: str) -> bool:
    """Update downloads_helper.rb with new platform definitions."""
    path = Path(REPO_PATH) / DOWNLOADS_HELPER_PATH

    if not path.exists():
        print(f"Error: File not found: {path}")
        return False

    with open(path, 'r') as f:
        content = f.read()

    # Get platforms from binaries config
    needed_platforms = get_platforms_from_binaries(branch_name)
    config = load_binaries_config_for_branch(branch_name)

    # Extract existing platforms
    existing, _, max_index = extract_existing_platforms(content)

    # Determine what needs to be added
    desktop_to_add = needed_platforms['desktop'] - set(existing.keys())
    server_to_add = needed_platforms['server'] - set(existing.keys())

    if not desktop_to_add and not server_to_add:
        print("No new platforms to add to downloads_helper.rb")
        return True

    # Generate new Platform.new() entries
    next_index = max_index + 1
    new_desktop_lines = []
    new_server_lines = []

    for platform in sorted(desktop_to_add):
        if platform in config.platform_metadata:
            metadata = config.platform_metadata[platform]
            new_desktop_lines.append(f"      Platform.new({next_index}, '{platform}', '{metadata.display_name}'),")
            next_index += 1

    for platform in sorted(server_to_add):
        if platform in config.platform_metadata:
            metadata = config.platform_metadata[platform]
            new_server_lines.append(f"      Platform.new({next_index}, '{platform}', '{metadata.display_name}'),")
            next_index += 1

    # Insert new platforms in the appropriate sections
    # Find the "platforms" array (desktop) and insert before the closing bracket
    if new_desktop_lines:
        # Find the last Platform.new in the platforms array
        desktop_section = re.search(r'def platforms\s*\[([^\]]+)\]', content, re.DOTALL)
        if desktop_section:
            # Find the last comma in this section
            section_text = desktop_section.group(1)
            last_platform = re.findall(r'Platform\.new\([^)]+\),', section_text)
            if last_platform:
                insertion_point = content.find(last_platform[-1]) + len(last_platform[-1])
                content = content[:insertion_point] + '\n' + '\n'.join(new_desktop_lines) + content[insertion_point:]

    # Find the "server_platforms" array and insert
    if new_server_lines:
        server_section = re.search(r'def server_platforms\s*\[([^\]]+)\]', content, re.DOTALL)
        if server_section:
            section_text = server_section.group(1)
            last_platform = re.findall(r'Platform\.new\([^)]+\),', section_text)
            if last_platform:
                insertion_point = content.find(last_platform[-1], content.find('def server_platforms')) + len(last_platform[-1])
                content = content[:insertion_point] + '\n' + '\n'.join(new_server_lines) + content[insertion_point:]

    with open(path, 'w') as f:
        f.write(content)

    print(f"Updated {DOWNLOADS_HELPER_PATH}")
    if new_desktop_lines:
        print(f"  Added {len(new_desktop_lines)} desktop platforms")
    if new_server_lines:
        print(f"  Added {len(new_server_lines)} server platforms")

    return True


def generate_downloads_json_entries(branch_name: str) -> dict:
    """Generate all download path entries from binaries config."""
    config = load_binaries_config_for_branch(branch_name)

    # Initialize all possible categories
    entries = {
        'oss_desktop_installer': {},
        'oss_desktop_archive': {},
        'oss_server_installer': {},
        'pro_desktop_installer': {},
        'pro_desktop_archive': {},
        'pro_server_installer': {},
        'pro_selinux_installer': {},
        'pro_selinux_archive': {},
        'pro_session_installer': {},
    }

    for file_config in config.files:
        if not file_config.rstudio_com:
            continue

        # Get the category for this file
        category = file_config.download_category

        # Get base path
        if file_config.arch:
            base_path = f"{file_config.product_type.value}/{file_config.platform}/{file_config.arch}"
        else:
            base_path = f"{file_config.product_type.value}/{file_config.platform}"

        # Create an entry for each rstudio_com target
        for platform_name in file_config.rstudio_com.targets:
            path = f"{base_path}/{file_config.filename_template}"
            entries[category][platform_name] = path

    return entries


def update_downloads_json(branch_name: str) -> bool:
    """Update downloads.json.erb with new download paths."""
    path = Path(REPO_PATH) / DOWNLOADS_JSON_PATH

    if not path.exists():
        print(f"Error: File not found: {path}")
        return False

    # Generate entries from binaries config
    entries = generate_downloads_json_entries(branch_name)

    # For now, just print what would be updated
    # Full implementation would parse ERB and insert entries
    print(f"Would update {DOWNLOADS_JSON_PATH}")
    for category, platforms in entries.items():
        if platforms:
            print(f"  {category}: {len(platforms)} platforms")

    # TODO: Implement ERB parsing and insertion
    # This is complex and may require manual review

    return True


def main():
    parser = argparse.ArgumentParser(description='Update platform mappings')
    parser.add_argument('--current-release-branch', required=True,
                        help='Current release branch name (e.g., globemaster-allium)')
    args = parser.parse_args()

    success = True
    success = update_downloads_helper(args.current_release_branch) and success
    success = update_downloads_json(args.current_release_branch) and success

    if not success:
        sys.exit(1)


if __name__ == '__main__':
    main()
