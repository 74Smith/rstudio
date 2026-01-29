#!/usr/bin/env python3
"""
Tests for update_download_redirs.py
"""
import pytest
import json
import os
import tempfile
from update_download_redirs import update_download_redirects, REDIRECTS_FILE


def test_update_download_redirects():
    """Test updating download2_redirects.json with a new version."""
    with tempfile.TemporaryDirectory() as tmpdir:
        original_dir = os.getcwd()
        try:
            os.chdir(tmpdir)

            # Create initial JSON file with existing entries
            initial_data = [
                {
                    "workbench_version": "2025.12.0",
                    "build_number": "350",
                    "pro_number": "3"
                },
                {
                    "workbench_version": "2025.11.0",
                    "build_number": "300",
                    "pro_number": "2"
                }
            ]

            with open(REDIRECTS_FILE, 'w') as f:
                json.dump(initial_data, f, indent=2)
                f.write('\n')

            # Run the update
            result = update_download_redirects("2026.01.0+392.pro5")

            assert result is True

            # Verify the file was updated correctly
            with open(REDIRECTS_FILE, 'r') as f:
                updated_data = json.load(f)

            # Check that array has 3 entries (2 original + 1 new)
            assert len(updated_data) == 3

            # Check that new entry is first (prepended)
            assert updated_data[0] == {
                "workbench_version": "2026.01.0",
                "build_number": "392",
                "pro_number": "5"
            }

            # Check that original entries are still there
            assert updated_data[1] == initial_data[0]
            assert updated_data[2] == initial_data[1]

        finally:
            os.chdir(original_dir)


def test_update_download_redirects_empty_array():
    """Test updating an empty redirects array."""
    with tempfile.TemporaryDirectory() as tmpdir:
        original_dir = os.getcwd()
        try:
            os.chdir(tmpdir)

            # Create empty array
            with open(REDIRECTS_FILE, 'w') as f:
                json.dump([], f)
                f.write('\n')

            result = update_download_redirects("2026.01.0+392.pro5")

            assert result is True

            with open(REDIRECTS_FILE, 'r') as f:
                updated_data = json.load(f)

            assert len(updated_data) == 1
            assert updated_data[0] == {
                "workbench_version": "2026.01.0",
                "build_number": "392",
                "pro_number": "5"
            }

        finally:
            os.chdir(original_dir)


def test_update_download_redirects_missing_file():
    """Test that the script errors when the file doesn't exist."""
    with tempfile.TemporaryDirectory() as tmpdir:
        original_dir = os.getcwd()
        try:
            os.chdir(tmpdir)

            result = update_download_redirects("2026.01.0+392.pro5")

            assert result is False

        finally:
            os.chdir(original_dir)


def test_update_download_redirects_invalid_json():
    """Test that the script errors on invalid JSON."""
    with tempfile.TemporaryDirectory() as tmpdir:
        original_dir = os.getcwd()
        try:
            os.chdir(tmpdir)

            # Create invalid JSON file
            with open(REDIRECTS_FILE, 'w') as f:
                f.write("{ invalid json }")

            result = update_download_redirects("2026.01.0+392.pro5")

            assert result is False

        finally:
            os.chdir(original_dir)


def test_update_download_redirects_invalid_version():
    """Test that the script errors on invalid version format."""
    with tempfile.TemporaryDirectory() as tmpdir:
        original_dir = os.getcwd()
        try:
            os.chdir(tmpdir)

            with open(REDIRECTS_FILE, 'w') as f:
                json.dump([], f)

            result = update_download_redirects("invalid-version")

            assert result is False

        finally:
            os.chdir(original_dir)


def test_update_download_redirects_not_array():
    """Test that the script errors when JSON is not an array."""
    with tempfile.TemporaryDirectory() as tmpdir:
        original_dir = os.getcwd()
        try:
            os.chdir(tmpdir)

            # Create JSON object instead of array
            with open(REDIRECTS_FILE, 'w') as f:
                json.dump({"key": "value"}, f)

            result = update_download_redirects("2026.01.0+392.pro5")

            assert result is False

        finally:
            os.chdir(original_dir)


def test_update_download_redirects_different_version():
    """Test updating with a different version format."""
    with tempfile.TemporaryDirectory() as tmpdir:
        original_dir = os.getcwd()
        try:
            os.chdir(tmpdir)

            initial_data = []

            with open(REDIRECTS_FILE, 'w') as f:
                json.dump(initial_data, f)

            result = update_download_redirects("2025.12.5+715.pro3")

            assert result is True

            with open(REDIRECTS_FILE, 'r') as f:
                updated_data = json.load(f)

            assert len(updated_data) == 1
            assert updated_data[0] == {
                "workbench_version": "2025.12.5",
                "build_number": "715",
                "pro_number": "3"
            }

        finally:
            os.chdir(original_dir)


if __name__ == "__main__":
    pytest.main([__file__, "-v"])
