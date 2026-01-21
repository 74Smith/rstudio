#!/usr/bin/env python3
import pytest
from pathlib import Path
import tempfile
from unittest.mock import patch
from update_version_files import update_version_files


def test_update_version_files():
    """Test updating version files in rstudio-web."""
    with tempfile.TemporaryDirectory() as tmpdir:
        repo_path = Path(tmpdir)
        links_dir = repo_path / "web" / "rstudio.org" / "site" / "links"
        links_dir.mkdir(parents=True)

        test_files = [
            "active.ver.html",
            "active.pro.ver.html",
            "passive.ver",
            "passive.pro.ver",
        ]
        for filename in test_files:
            (links_dir / filename).write_text("old-version\n")

        # Run the update with mocked REPO_PATH
        os_version = "2026.01.0+392"
        pro_version = "2026.01.0+392.pro5"

        with patch('update_version_files.REPO_PATH', str(repo_path)):
            result = update_version_files(os_version, pro_version)

        assert result is True
        assert (links_dir / "active.ver.html").read_text() == f"{os_version}\n"
        assert (links_dir / "active.pro.ver.html").read_text() == f"{pro_version}\n"
        assert (links_dir / "passive.ver").read_text() == f"{os_version}\n"
        assert (links_dir / "passive.pro.ver").read_text() == f"{pro_version}\n"


def test_update_version_files_missing_files():
    """Test that the script errors when expected files don't exist."""
    with tempfile.TemporaryDirectory() as tmpdir:
        repo_path = Path(tmpdir)

        links_dir = repo_path / "web" / "rstudio.org" / "site" / "links"
        links_dir.mkdir(parents=True)

        os_version = "2026.01.0+392"
        pro_version = "2026.01.0+392.pro5"

        with patch('update_version_files.REPO_PATH', str(repo_path)):
            result = update_version_files(os_version, pro_version)

        assert result is False


def test_update_version_files_nonexistent_repo():
    """Test that the script handles a nonexistent repository path."""
    with patch('update_version_files.REPO_PATH', '/nonexistent/path/to/repo'):
        result = update_version_files("2026.01.0+392", "2026.01.0+392.pro5")
    assert result is False


def test_update_version_files_different_versions():
    """Test updating with different version formats."""
    with tempfile.TemporaryDirectory() as tmpdir:
        repo_path = Path(tmpdir)

        links_dir = repo_path / "web" / "rstudio.org" / "site" / "links"
        links_dir.mkdir(parents=True)

        test_files = [
            "active.ver.html",
            "active.pro.ver.html",
            "passive.ver",
            "passive.pro.ver",
        ]
        for filename in test_files:
            (links_dir / filename).write_text("old-version\n")

        os_version = "2025.12.5+715"
        pro_version = "2025.12.5+715.pro3"

        with patch('update_version_files.REPO_PATH', str(repo_path)):
            result = update_version_files(os_version, pro_version)

        assert result is True

        assert (links_dir / "active.ver.html").read_text() == f"{os_version}\n"
        assert (links_dir / "active.pro.ver.html").read_text() == f"{pro_version}\n"
        assert (links_dir / "passive.ver").read_text() == f"{os_version}\n"
        assert (links_dir / "passive.pro.ver").read_text() == f"{pro_version}\n"


if __name__ == "__main__":
    pytest.main([__file__, "-v"])
