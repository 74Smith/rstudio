#!/usr/bin/env python3
"""
Tests for update_featured_branch.py
"""
import tempfile
from pathlib import Path
import pytest

import update_featured_branch as ufb_module
from update_featured_branch import update_featured_branch


def test_update_featured_branch_from_false(monkeypatch):
    """Test updating featured flag from false to true."""
    with tempfile.TemporaryDirectory() as tmpdir:
        next_release_branch = "cherry-blossom"
        index_dir = Path(tmpdir) / "content" / "rstudio" / next_release_branch
        index_dir.mkdir(parents=True)

        index_file = index_dir / "_index.md"
        index_file.write_text("""---
title: Cherry Blossom
date: 2026-01-01
version: "2026.01"
type: branch
featured: false
---
""")

        # Override the hardcoded REPO_PATH for testing
        monkeypatch.setattr(ufb_module, 'REPO_PATH', tmpdir)

        update_featured_branch(next_release_branch)

        content = index_file.read_text()
        assert "featured: true" in content
        assert "featured: false" not in content


def test_update_featured_branch_add_flag(monkeypatch):
    """Test adding featured flag when it doesn't exist."""
    with tempfile.TemporaryDirectory() as tmpdir:
        next_release_branch = "cherry-blossom"
        index_dir = Path(tmpdir) / "content" / "rstudio" / next_release_branch
        index_dir.mkdir(parents=True)

        index_file = index_dir / "_index.md"
        index_file.write_text("""---
title: Cherry Blossom
date: 2026-01-01
version: "2026.01"
type: branch
---
""")

        # Override the hardcoded REPO_PATH for testing
        monkeypatch.setattr(ufb_module, 'REPO_PATH', tmpdir)

        update_featured_branch(next_release_branch)

        content = index_file.read_text()
        assert "featured: true" in content
        # Verify it's after the type: branch line
        lines = content.split('\n')
        type_line_idx = next(i for i, line in enumerate(lines) if 'type: branch' in line)
        featured_line_idx = next(i for i, line in enumerate(lines) if 'featured: true' in line)
        assert featured_line_idx == type_line_idx + 1


def test_update_featured_branch_already_true(monkeypatch):
    """Test when featured is already true."""
    with tempfile.TemporaryDirectory() as tmpdir:
        next_release_branch = "cherry-blossom"
        index_dir = Path(tmpdir) / "content" / "rstudio" / next_release_branch
        index_dir.mkdir(parents=True)

        index_file = index_dir / "_index.md"
        original_content = """---
title: Cherry Blossom
date: 2026-01-01
version: "2026.01"
type: branch
featured: true
---
"""
        index_file.write_text(original_content)

        # Override the hardcoded REPO_PATH for testing
        monkeypatch.setattr(ufb_module, 'REPO_PATH', tmpdir)

        update_featured_branch(next_release_branch)

        content = index_file.read_text()
        assert content == original_content


def test_update_featured_branch_invalid_branch_name(monkeypatch):
    """Test that invalid branch names raise ValueError."""
    with tempfile.TemporaryDirectory() as tmpdir:
        monkeypatch.setattr(ufb_module, 'REPO_PATH', tmpdir)

        with pytest.raises(ValueError, match="Invalid branch name"):
            update_featured_branch("../etc/passwd")

        with pytest.raises(ValueError, match="Invalid branch name"):
            update_featured_branch("UPPERCASE")

        with pytest.raises(ValueError, match="Invalid branch name"):
            update_featured_branch("has spaces")


if __name__ == "__main__":
    pytest.main([__file__, "-v"])
