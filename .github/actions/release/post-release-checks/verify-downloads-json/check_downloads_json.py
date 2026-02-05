#!/usr/bin/env python3
"""
Verify downloads.json contains the correct version information after a release.

This script verifies that the downloads.json file at posit.co contains the
expected OS and Pro versions for RStudio/Workbench.
"""
import argparse
import json
import sys
from urllib.request import urlopen
from urllib.error import URLError, HTTPError


DOWNLOADS_JSON_URL = 'https://posit.co/wp-content/uploads/downloads.json'


def fetch_downloads_json() -> dict:
    """
    Fetch the downloads.json file from posit.co.

    Returns:
        Parsed JSON as a dictionary

    Raises:
        Exception if fetch fails
    """
    try:
        print(f"Fetching {DOWNLOADS_JSON_URL}...")
        with urlopen(DOWNLOADS_JSON_URL, timeout=30) as response:
            data = response.read().decode('utf-8')
            return json.loads(data)
    except HTTPError as e:
        raise Exception(f"HTTP error fetching downloads.json: {e.code} {e.reason}")
    except URLError as e:
        raise Exception(f"URL error fetching downloads.json: {e.reason}")
    except json.JSONDecodeError as e:
        raise Exception(f"Failed to parse downloads.json as JSON: {e}")
    except Exception as e:
        raise Exception(f"Unexpected error fetching downloads.json: {e}")


def verify_version(data: dict, path: list[str], expected_version: str, label: str) -> bool:
    """
    Verify a version at a specific path in the JSON data.

    Args:
        data: The parsed downloads.json data
        path: List of keys to navigate to the version field
        expected_version: The expected version string
        label: Human-readable label for this version (e.g., "Open Source")

    Returns:
        True if version matches, False otherwise
    """
    try:
        # Navigate to the version field
        current = data
        for key in path:
            if key not in current:
                print(f"✗ {label}: Key '{key}' not found in path {' -> '.join(path)}")
                return False
            current = current[key]

        actual_version = current
        if actual_version == expected_version:
            print(f"✓ {label}: Version {actual_version} matches expected")
            return True
        else:
            print(f"✗ {label}: Version mismatch!")
            print(f"  Expected: {expected_version}")
            print(f"  Actual:   {actual_version}")
            return False

    except Exception as e:
        print(f"✗ {label}: Error checking version: {e}")
        return False


def check_downloads_json(os_version: str, pro_version: str) -> bool:
    """
    Verify that downloads.json contains the expected versions.

    Args:
        os_version: Expected open source version (e.g., 2026.01.0+392)
        pro_version: Expected pro version (e.g., 2026.01.0+392.pro5)

    Returns:
        True if all versions match, False otherwise
    """
    print("=" * 80)
    print("Verifying downloads.json")
    print("=" * 80)
    print(f"Expected OS version:  {os_version}")
    print(f"Expected Pro version: {pro_version}")
    print()

    try:
        data = fetch_downloads_json()
        print("✓ Successfully fetched downloads.json")
        print()

        # Get actual versions for summary
        os_actual = data.get('rstudio', {}).get('open_source', {}).get('stable', {}).get('version', 'N/A')
        pro_actual = data.get('rstudio', {}).get('pro', {}).get('stable', {}).get('version', 'N/A')

        # Verify open source version
        print("Checking versions...")
        os_valid = verify_version(
            data,
            ['rstudio', 'open_source', 'stable', 'version'],
            os_version,
            "RStudio IDE (Open Source)"
        )

        # Verify pro version
        pro_valid = verify_version(
            data,
            ['rstudio', 'pro', 'stable', 'version'],
            pro_version,
            "RStudio Workbench (Pro)"
        )

        # Write summary
        import os
        github_step_summary = os.getenv('GITHUB_STEP_SUMMARY')
        if github_step_summary:
            with open(github_step_summary, 'a') as f:
                f.write("# Downloads JSON Verification\n\n")
                f.write("## Version Check Results\n\n")
                f.write("| Product | Expected | Actual | Status |\n")
                f.write("|---------|----------|--------|--------|\n")

                os_icon = "✅" if os_valid else "❌"
                f.write(f"| RStudio IDE (Open Source) | {os_version} | {os_actual} | {os_icon} |\n")

                pro_icon = "✅" if pro_valid else "❌"
                f.write(f"| RStudio Workbench (Pro) | {pro_version} | {pro_actual} | {pro_icon} |\n")

                f.write("\n")

                if os_valid and pro_valid:
                    f.write("## ✅ All Versions Match\n\n")
                    f.write("The downloads.json file contains the correct version information.\n")
                else:
                    f.write("## ❌ Version Mismatch Detected\n\n")
                    f.write("The downloads.json file does not contain the expected versions.\n")

        print()
        print("=" * 80)
        if os_valid and pro_valid:
            print("✓ All versions verified successfully!")
            print("=" * 80)
            return True
        else:
            print("✗ Version verification failed!")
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
                f.write("# Downloads JSON Verification\n\n")
                f.write("## ❌ Error\n\n")
                f.write(f"Failed to verify downloads.json:\n\n")
                f.write(f"```\n{e}\n```\n")

        return False


def main():
    parser = argparse.ArgumentParser(
        description="Verify downloads.json contains the correct release versions"
    )
    parser.add_argument(
        "--os-version",
        required=True,
        help="Expected open source version (e.g., 2026.01.0+392)"
    )
    parser.add_argument(
        "--pro-version",
        required=True,
        help="Expected pro version (e.g., 2026.01.0+392.pro5)"
    )

    args = parser.parse_args()

    success = check_downloads_json(args.os_version, args.pro_version)

    if not success:
        sys.exit(1)


if __name__ == "__main__":
    main()
