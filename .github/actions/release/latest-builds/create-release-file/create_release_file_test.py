#!/usr/bin/env python3
"""
Tests for create_release_file.py
"""
import tempfile
from pathlib import Path
import pytest

import create_release_file as crf_module
from create_release_file import create_release_file


def test_create_release_file(monkeypatch):
    """Test creating a release file."""
    with tempfile.TemporaryDirectory() as tmpdir:
        pro_version = "2026.01.0+392.pro5"
        current_release_branch = "cherry-blossom"

        # Override the hardcoded REPO_PATH for testing
        monkeypatch.setattr(crf_module, 'REPO_PATH', tmpdir)

        create_release_file(pro_version, current_release_branch)

        # Check that the file was created
        release_file = Path(tmpdir) / "content" / "rstudio" / current_release_branch / "release" / f"{pro_version}.md"
        assert release_file.exists()

        # Check the content
        content = release_file.read_text()
        assert f"version: {pro_version}" in content
        assert "docs_version: 2026.01.0" in content
        assert "type: release" in content
        assert "https://docs.posit.co/ide/news/#rstudio-2026.01.0" in content


def test_create_release_file_invalid_version(monkeypatch):
    """Test that invalid version raises ValueError."""
    with tempfile.TemporaryDirectory() as tmpdir:
        monkeypatch.setattr(crf_module, 'REPO_PATH', tmpdir)

        with pytest.raises(ValueError, match="Invalid version format"):
            create_release_file("invalid-version", "cherry-blossom")


def test_create_release_file_invalid_branch_name(monkeypatch):
    """Test that invalid branch name raises ValueError."""
    with tempfile.TemporaryDirectory() as tmpdir:
        monkeypatch.setattr(crf_module, 'REPO_PATH', tmpdir)

        with pytest.raises(ValueError, match="Invalid branch name"):
            create_release_file("2026.01.0+392.pro5", "../etc/passwd")

        with pytest.raises(ValueError, match="Invalid branch name"):
            create_release_file("2026.01.0+392.pro5", "UPPERCASE")

        with pytest.raises(ValueError, match="Invalid branch name"):
            create_release_file("2026.01.0+392.pro5", "has spaces")


if __name__ == "__main__":
    pytest.main([__file__, "-v"])
