#!/usr/bin/env python3
"""
Unit tests for release_name.py
"""
import unittest
from pathlib import Path
import tempfile
import os

from release_name import (
    parse_release_name,
    read_release_file,
    get_next_release_branch
)


class TestParseReleaseName(unittest.TestCase):
    """Test the parse_release_name function."""

    def test_standard_two_word_name(self):
        """Test parsing a standard two-word release name."""
        self.assertEqual(parse_release_name("Globemaster Allium"), "globemaster-allium")
        self.assertEqual(parse_release_name("Cherry Blossom"), "cherry-blossom")
        self.assertEqual(parse_release_name("Ghost Orchid"), "ghost-orchid")

    def test_lowercase_input(self):
        """Test that lowercase input is handled correctly."""
        self.assertEqual(parse_release_name("globemaster allium"), "globemaster-allium")
        self.assertEqual(parse_release_name("cherry blossom"), "cherry-blossom")

    def test_mixed_case_input(self):
        """Test mixed case input."""
        self.assertEqual(parse_release_name("GLOBEMASTER ALLIUM"), "globemaster-allium")
        self.assertEqual(parse_release_name("GlobeMaster Allium"), "globemaster-allium")
        self.assertEqual(parse_release_name("cherry BLOSSOM"), "cherry-blossom")

    def test_extra_whitespace(self):
        """Test handling of extra whitespace."""
        self.assertEqual(parse_release_name("  Globemaster Allium  "), "globemaster-allium")
        self.assertEqual(parse_release_name("Cherry  Blossom"), "cherry-blossom")
        self.assertEqual(parse_release_name("  Ghost   Orchid  "), "ghost-orchid")
        self.assertEqual(parse_release_name("Tulip\tTree"), "tulip-tree")

    def test_single_word_name(self):
        """Test single-word names (edge case)."""
        self.assertEqual(parse_release_name("Magnolia"), "magnolia")
        self.assertEqual(parse_release_name("  Dahlia  "), "dahlia")

    def test_three_word_name(self):
        """Test three-word names (edge case)."""
        self.assertEqual(parse_release_name("Blue Mist Flower"), "blue-mist-flower")
        self.assertEqual(parse_release_name("Yellow Water Lily"), "yellow-water-lily")

    def test_empty_string(self):
        """Test that empty strings raise ValueError."""
        with self.assertRaises(ValueError) as cm:
            parse_release_name("")
        self.assertIn("cannot be empty", str(cm.exception))

    def test_whitespace_only(self):
        """Test that whitespace-only strings raise ValueError."""
        with self.assertRaises(ValueError) as cm:
            parse_release_name("   ")
        self.assertIn("cannot be empty", str(cm.exception))

    def test_invalid_characters(self):
        """Test that invalid characters raise ValueError."""
        with self.assertRaises(ValueError) as cm:
            parse_release_name("Cherry-Blossom")
        self.assertIn("Invalid release name", str(cm.exception))

        with self.assertRaises(ValueError) as cm:
            parse_release_name("Cherry_Blossom")
        self.assertIn("Invalid release name", str(cm.exception))

        with self.assertRaises(ValueError) as cm:
            parse_release_name("Cherry Blossom!")
        self.assertIn("Invalid release name", str(cm.exception))

        with self.assertRaises(ValueError) as cm:
            parse_release_name("Cherry.Blossom")
        self.assertIn("Invalid release name", str(cm.exception))

    def test_numbers_in_name(self):
        """Test that numbers are not allowed."""
        with self.assertRaises(ValueError) as cm:
            parse_release_name("Cherry Blossom 2")
        self.assertIn("Invalid release name", str(cm.exception))

        with self.assertRaises(ValueError) as cm:
            parse_release_name("Magnolia v2")
        self.assertIn("Invalid release name", str(cm.exception))


class TestReadReleaseFile(unittest.TestCase):
    """Test the read_release_file function."""

    def test_read_valid_file(self):
        """Test reading a valid RELEASE file."""
        with tempfile.NamedTemporaryFile(mode='w', delete=False, suffix='.txt') as f:
            f.write("Globemaster Allium\n")
            temp_path = f.name

        try:
            result = read_release_file(Path(temp_path))
            self.assertEqual(result, "Globemaster Allium")
        finally:
            os.unlink(temp_path)

    def test_read_file_with_extra_whitespace(self):
        """Test reading a file with extra whitespace."""
        with tempfile.NamedTemporaryFile(mode='w', delete=False, suffix='.txt') as f:
            f.write("  Cherry Blossom  \n")
            temp_path = f.name

        try:
            result = read_release_file(Path(temp_path))
            self.assertEqual(result, "Cherry Blossom")
        finally:
            os.unlink(temp_path)

    def test_read_file_with_multiple_lines(self):
        """Test that only the first line is read."""
        with tempfile.NamedTemporaryFile(mode='w', delete=False, suffix='.txt') as f:
            f.write("Ghost Orchid\nSecond line\nThird line\n")
            temp_path = f.name

        try:
            result = read_release_file(Path(temp_path))
            self.assertEqual(result, "Ghost Orchid")
        finally:
            os.unlink(temp_path)

    def test_read_empty_file(self):
        """Test that empty files raise ValueError."""
        with tempfile.NamedTemporaryFile(mode='w', delete=False, suffix='.txt') as f:
            temp_path = f.name

        try:
            with self.assertRaises(ValueError) as cm:
                read_release_file(Path(temp_path))
            self.assertIn("empty", str(cm.exception).lower())
        finally:
            os.unlink(temp_path)

    def test_read_whitespace_only_file(self):
        """Test that files with only whitespace raise ValueError."""
        with tempfile.NamedTemporaryFile(mode='w', delete=False, suffix='.txt') as f:
            f.write("   \n  \n")
            temp_path = f.name

        try:
            with self.assertRaises(ValueError) as cm:
                read_release_file(Path(temp_path))
            self.assertIn("empty", str(cm.exception).lower())
        finally:
            os.unlink(temp_path)

    def test_read_nonexistent_file(self):
        """Test that nonexistent files raise FileNotFoundError."""
        with self.assertRaises(FileNotFoundError):
            read_release_file(Path("/nonexistent/path/to/RELEASE"))

    def test_read_file_no_newline(self):
        """Test reading a file without a trailing newline."""
        with tempfile.NamedTemporaryFile(mode='w', delete=False, suffix='.txt') as f:
            f.write("Tulip Tree")
            temp_path = f.name

        try:
            result = read_release_file(Path(temp_path))
            self.assertEqual(result, "Tulip Tree")
        finally:
            os.unlink(temp_path)


class TestGetNextReleaseBranch(unittest.TestCase):
    """Test the get_next_release_branch function."""

    def test_get_branch_from_valid_file(self):
        """Test getting branch name from a valid RELEASE file."""
        with tempfile.NamedTemporaryFile(mode='w', delete=False, suffix='.txt') as f:
            f.write("Globemaster Allium\n")
            temp_path = f.name

        try:
            result = get_next_release_branch(Path(temp_path))
            self.assertEqual(result, "globemaster-allium")
        finally:
            os.unlink(temp_path)

    def test_get_branch_with_whitespace(self):
        """Test getting branch name with extra whitespace in file."""
        with tempfile.NamedTemporaryFile(mode='w', delete=False, suffix='.txt') as f:
            f.write("  Cherry   Blossom  \n")
            temp_path = f.name

        try:
            result = get_next_release_branch(Path(temp_path))
            self.assertEqual(result, "cherry-blossom")
        finally:
            os.unlink(temp_path)

    def test_get_branch_from_empty_file(self):
        """Test that empty files raise ValueError."""
        with tempfile.NamedTemporaryFile(mode='w', delete=False, suffix='.txt') as f:
            temp_path = f.name

        try:
            with self.assertRaises(ValueError):
                get_next_release_branch(Path(temp_path))
        finally:
            os.unlink(temp_path)

    def test_get_branch_from_nonexistent_file(self):
        """Test that nonexistent files raise FileNotFoundError."""
        with self.assertRaises(FileNotFoundError):
            get_next_release_branch(Path("/nonexistent/path/to/RELEASE"))

    def test_get_branch_with_invalid_content(self):
        """Test that invalid content raises ValueError."""
        with tempfile.NamedTemporaryFile(mode='w', delete=False, suffix='.txt') as f:
            f.write("Invalid-Name-With-Dashes\n")
            temp_path = f.name

        try:
            with self.assertRaises(ValueError):
                get_next_release_branch(Path(temp_path))
        finally:
            os.unlink(temp_path)


if __name__ == '__main__':
    unittest.main()
