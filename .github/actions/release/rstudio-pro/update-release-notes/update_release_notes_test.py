#!/usr/bin/env python3
"""Tests for update_release_notes.py"""

import pytest
from pathlib import Path
from update_release_notes import (
    short_version,
    flower_name_pretty,
    extract_news_content,
    insert_after,
    release_notes_exist,
    update_release_notes,
)


SAMPLE_NEWS_FILE = """## RStudio 2026.04.0 "Globemaster Allium" Release Notes

### New
#### RStudio
- Feature 1
- Feature 2

#### Posit Workbench
- Workbench feature 1

### Fixed
#### RStudio
- Fix 1

#### Posit Workbench
- Workbench fix 1

### Dependencies
- Ace 1.43.5
- Quarto 1.8.26
"""


SAMPLE_RELEASE_NOTES = """---
format:
  html:
    toc: true
    toc-depth: 3
---

## Introduction

This page provides the release notes associated with each release of RStudio and Posit Workbench. Please contact customer support using the [Posit support form](https://support.posit.co/hc/en-us/requests/new) for questions about the described changes.

<!-- release-notes-insertion-point: do not remove -->

## 2026.01.0 {#rstudio-2026.01.0}

| **"Apple Blossom"** | Date: 2026-01-06

### New
- Some existing content
"""


class TestShortVersion:
    def test_with_pro_suffix(self):
        assert short_version("2026.01.0+392.pro5") == "2026.01.0"

    def test_with_build_number(self):
        assert short_version("2026.01.0+392") == "2026.01.0"

    def test_simple_version(self):
        assert short_version("2026.01.0") == "2026.01.0"

    def test_patch_version(self):
        assert short_version("2026.01.1+500.pro3") == "2026.01.1"


class TestFlowerNamePretty:
    def test_two_word_name(self):
        assert flower_name_pretty("apple-blossom") == "Apple Blossom"

    def test_single_word(self):
        assert flower_name_pretty("orchid") == "Orchid"

    def test_three_word_name(self):
        assert flower_name_pretty("globemaster-allium-flower") == "Globemaster Allium Flower"


class TestExtractNewsContent:
    def test_extract_after_release_notes_header(self):
        content = extract_news_content(SAMPLE_NEWS_FILE)
        # Should not include the header line (with version and codename)
        assert '## RStudio 2026.04.0 "Globemaster Allium" Release Notes' not in content
        # Should include the content
        assert "### New" in content
        assert "Feature 1" in content
        assert "Posit Workbench" in content

    def test_extract_from_empty_file(self):
        content = extract_news_content("")
        assert content == ""

    def test_extract_without_standard_header(self):
        non_standard = """Some header

### New
- Item 1
"""
        content = extract_news_content(non_standard)
        assert "### New" in content


class TestInsertAfter:
    def test_insert_after_marker(self):
        content = "Hello MARKER World"
        result = insert_after(content, "MARKER", " INSERTED")
        assert result == "Hello MARKER INSERTED World"

    def test_marker_at_end(self):
        content = "Hello MARKER"
        result = insert_after(content, "MARKER", " INSERTED")
        assert result == "Hello MARKER INSERTED"

    def test_marker_not_found(self):
        content = "Hello World"
        with pytest.raises(ValueError, match="Marker not found"):
            insert_after(content, "MISSING", " INSERTED ")


class TestReleaseNotesExist:
    def test_version_exists(self):
        assert release_notes_exist(SAMPLE_RELEASE_NOTES, "2026.01.0") is True

    def test_version_not_exists(self):
        assert release_notes_exist(SAMPLE_RELEASE_NOTES, "2026.04.0") is False

    def test_partial_match_not_found(self):
        # Shouldn't match just the version number without the full header format
        content = "Some text with 2026.01.0 mentioned"
        assert release_notes_exist(content, "2026.01.0") is False


class TestUpdateReleaseNotes:
    def test_update_release_notes_success(self, tmp_path):
        # Setup directory structure
        docs_news_dir = tmp_path / "docs" / "news"
        docs_news_dir.mkdir(parents=True)

        version_news_dir = tmp_path / "version" / "news"
        version_news_dir.mkdir(parents=True)

        # Create release notes file
        release_notes_path = docs_news_dir / "index.qmd"
        release_notes_path.write_text(SAMPLE_RELEASE_NOTES)

        # Create NEWS file
        news_path = version_news_dir / "NEWS-2026.04.0-globemaster-allium.md"
        news_path.write_text(SAMPLE_NEWS_FILE)

        # Run update
        success, message = update_release_notes(
            "2026.04.0+500",
            "2026.04.0+500.pro3",
            "globemaster-allium",
            repo_root=tmp_path
        )

        # Verify success
        assert success is True
        assert "Updated" in message

        # Verify content was inserted
        updated_content = release_notes_path.read_text()
        assert "## 2026.04.0 {#rstudio-2026.04.0}" in updated_content
        assert '"Globemaster Allium"' in updated_content
        assert "Feature 1" in updated_content
        assert "Workbench feature 1" in updated_content

        # Verify it was inserted after the introduction
        marker_pos = updated_content.find("<!-- release-notes-insertion-point")
        new_section_pos = updated_content.find("## 2026.04.0")
        old_section_pos = updated_content.find("## 2026.01.0")
        assert marker_pos < new_section_pos < old_section_pos

    def test_update_release_notes_missing_news_file(self, tmp_path):
        # Setup directory structure without NEWS file
        docs_news_dir = tmp_path / "docs" / "news"
        docs_news_dir.mkdir(parents=True)

        version_news_dir = tmp_path / "version" / "news"
        version_news_dir.mkdir(parents=True)

        # Create release notes file
        release_notes_path = docs_news_dir / "index.qmd"
        release_notes_path.write_text(SAMPLE_RELEASE_NOTES)

        # Run update (no NEWS file exists)
        success, message = update_release_notes(
            "2026.04.0+500",
            "2026.04.0+500.pro3",
            "globemaster-allium",
            repo_root=tmp_path
        )

        # Verify failure
        assert success is False
        assert "NEWS file not found" in message

    def test_update_release_notes_missing_release_notes_file(self, tmp_path):
        # Setup directory structure without release notes file
        version_news_dir = tmp_path / "version" / "news"
        version_news_dir.mkdir(parents=True)

        # Create NEWS file only
        news_path = version_news_dir / "NEWS-2026.04.0-globemaster-allium.md"
        news_path.write_text(SAMPLE_NEWS_FILE)

        # Run update (no release notes file exists)
        success, message = update_release_notes(
            "2026.04.0+500",
            "2026.04.0+500.pro3",
            "globemaster-allium",
            repo_root=tmp_path
        )

        # Verify failure
        assert success is False
        assert "Release notes file not found" in message

    def test_update_release_notes_missing_marker(self, tmp_path):
        # Setup directory structure
        docs_news_dir = tmp_path / "docs" / "news"
        docs_news_dir.mkdir(parents=True)

        version_news_dir = tmp_path / "version" / "news"
        version_news_dir.mkdir(parents=True)

        # Create release notes file without the expected marker
        release_notes_path = docs_news_dir / "index.qmd"
        release_notes_path.write_text("Some content without the marker")

        # Create NEWS file
        news_path = version_news_dir / "NEWS-2026.04.0-globemaster-allium.md"
        news_path.write_text(SAMPLE_NEWS_FILE)

        # Run update
        success, message = update_release_notes(
            "2026.04.0+500",
            "2026.04.0+500.pro3",
            "globemaster-allium",
            repo_root=tmp_path
        )

        # Verify failure
        assert success is False
        assert "Marker not found" in message

    def test_repo_path_not_exists(self):
        success, message = update_release_notes(
            "2026.04.0+500",
            "2026.04.0+500.pro3",
            "globemaster-allium",
            repo_root=Path("/nonexistent/path")
        )

        assert success is False
        assert "does not exist" in message

    def test_skip_when_release_notes_already_exist(self, tmp_path):
        """Test that we skip if release notes for this version already exist."""
        # Setup directory structure
        docs_news_dir = tmp_path / "docs" / "news"
        docs_news_dir.mkdir(parents=True)

        version_news_dir = tmp_path / "version" / "news"
        version_news_dir.mkdir(parents=True)

        # Create release notes file - note: 2026.01.0 already exists in SAMPLE_RELEASE_NOTES
        release_notes_path = docs_news_dir / "index.qmd"
        release_notes_path.write_text(SAMPLE_RELEASE_NOTES)
        original_content = SAMPLE_RELEASE_NOTES

        # Create NEWS file for the same version that already exists
        news_path = version_news_dir / "NEWS-2026.01.0-apple-blossom.md"
        news_path.write_text(SAMPLE_NEWS_FILE)

        # Run update for a version that already exists
        success, message = update_release_notes(
            "2026.01.0+392",
            "2026.01.0+392.pro5",
            "apple-blossom",
            repo_root=tmp_path
        )

        # Verify success but skipped
        assert success is True
        assert "already exist" in message
        assert "skipping" in message

        # Verify file was not modified
        assert release_notes_path.read_text() == original_content


if __name__ == "__main__":
    pytest.main([__file__, "-v"])
