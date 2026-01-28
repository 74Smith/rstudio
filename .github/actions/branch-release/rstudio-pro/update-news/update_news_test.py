#!/usr/bin/env python3
"""Tests for update_news.py"""

import pytest
from update_news import (
    get_codename_from_news,
    merge_news_files,
    create_merged_news_file,
    reset_news_files,
    validate_version_format
)


SAMPLE_NEWS_MD = """## RStudio 2026.04.0 "Globemaster Allium" Release Notes

### New
- Feature 1
- Feature 2

### Fixed
- Fix 1
- Fix 2

### Upgrade Instructions

### Dependencies
- Ace 1.43.5
- Quarto 1.8.26
"""


SAMPLE_GITHUB_NEWS = """## Posit Workbench 2026.04.0 "Globemaster Allium" Release Notes

### New
- Workbench feature 1

### Fixed
- Workbench fix 1

### Upgrade Instructions

### Dependencies
-"""


class TestValidateVersionFormat:
    def test_valid_versions(self):
        assert validate_version_format("2026.04.0") is True
        assert validate_version_format("2025.12.1") is True
        assert validate_version_format("2024.01.0") is True
        assert validate_version_format("2023.09.10") is True

    def test_invalid_versions(self):
        assert validate_version_format("26.04.0") is False  # Year too short
        assert validate_version_format("2026.4.0") is False  # Month not zero-padded
        assert validate_version_format("2026.04") is False  # Missing patch
        assert validate_version_format("2026.04.0.1") is False  # Extra segment
        assert validate_version_format("v2026.04.0") is False  # Has 'v' prefix
        assert validate_version_format("2026-04-0") is False  # Wrong separator
        assert validate_version_format("") is False  # Empty string
        assert validate_version_format("invalid") is False  # Not a version


class TestGetCodename:
    def test_extract_codename(self):
        codename = get_codename_from_news(SAMPLE_NEWS_MD)
        assert codename == "Globemaster Allium"

    def test_extract_codename_empty(self):
        codename = get_codename_from_news("")
        assert codename == ""

    def test_extract_codename_malformed(self):
        malformed = "## Some other header"
        codename = get_codename_from_news(malformed)
        assert codename == ""


class TestMergeNewsFiles:
    def test_merge_both_files(self, tmp_path):
        news_path = tmp_path / "NEWS.md"
        github_news_path = tmp_path / ".github" / "NEWS.md"
        github_news_path.parent.mkdir(parents=True)

        news_path.write_text(SAMPLE_NEWS_MD)
        github_news_path.write_text(SAMPLE_GITHUB_NEWS)

        merged = merge_news_files(news_path, github_news_path)
        assert "## RStudio 2026.04.0" in merged
        assert "Globemaster Allium" in merged

    def test_merge_collates_sections_correctly(self, tmp_path):
        """Test that merging properly collates items under product headers."""
        news_path = tmp_path / "NEWS.md"
        github_news_path = tmp_path / ".github" / "NEWS.md"
        github_news_path.parent.mkdir(parents=True)

        # NEWS.md has RStudio items (no product subsections)
        news_md_content = """## RStudio 2026.04.0 "Globemaster Allium" Release Notes

### New
- Feature A
- Feature B

### Fixed
- Fix A

### Upgrade Instructions

### Dependencies
- Ace 1.43.5
"""

        # .github/NEWS.md has Workbench items (no product subsections)
        github_news_content = """## Posit Workbench 2026.04.0 "Globemaster Allium" Release Notes

### New
- Workbench Feature A
- Workbench Feature B

### Fixed
- Workbench Fix A
- Workbench Fix B

### Upgrade Instructions

### Dependencies
- Quarto 1.8.26
"""

        news_path.write_text(news_md_content)
        github_news_path.write_text(github_news_content)

        merged = merge_news_files(news_path, github_news_path)

        # Verify structure: should have both products under each section
        assert "### New" in merged
        assert "#### RStudio" in merged
        assert "#### Posit Workbench" in merged

        # Verify RStudio items are present
        assert "- Feature A" in merged
        assert "- Feature B" in merged
        assert "- Fix A" in merged

        # Verify Workbench items are present
        assert "- Workbench Feature A" in merged
        assert "- Workbench Feature B" in merged
        assert "- Workbench Fix A" in merged
        assert "- Workbench Fix B" in merged

        # Verify dependencies are merged (no product subsections)
        assert "### Dependencies" in merged
        assert "- Ace 1.43.5" in merged
        assert "- Quarto 1.8.26" in merged
        # Dependencies should NOT have product subsections
        deps_section = merged[merged.find("### Dependencies"):]
        assert "#### RStudio" not in deps_section or deps_section.find("#### RStudio") > deps_section.find("### ")

        # Verify product order (RStudio should come before Posit Workbench)
        rstudio_idx = merged.find("#### RStudio")
        workbench_idx = merged.find("#### Posit Workbench")
        assert rstudio_idx < workbench_idx, "RStudio should appear before Posit Workbench"

        # Verify no empty sections with just "-" are included
        assert "#### RStudio\n-\n" not in merged
        assert "#### Posit Workbench\n-\n" not in merged

    def test_dependencies_are_sorted_and_unique(self, tmp_path):
        """Test that dependencies from both OS and PRO are joined, deduplicated, and sorted."""
        news_path = tmp_path / "NEWS.md"
        github_news_path = tmp_path / ".github" / "NEWS.md"
        github_news_path.parent.mkdir(parents=True)

        # NEWS.md with some dependencies
        news_md_content = """## RStudio 2026.04.0 "Globemaster Allium" Release Notes

### New
- Feature A

### Fixed
- Fix A

### Upgrade Instructions

### Dependencies
- Quarto 1.8.26
- Ace 1.43.5
- Pandoc 3.1.1
- Quarto 1.8.26
"""

        # .github/NEWS.md with overlapping and additional dependencies
        github_news_content = """## Posit Workbench 2026.04.0 "Globemaster Allium" Release Notes

### New
- Workbench Feature A

### Fixed
- Workbench Fix A

### Upgrade Instructions

### Dependencies
- Ace 1.43.5
- RSPM 2024.12.0
- Quarto 1.8.26
- Connect 2024.11.0
"""

        news_path.write_text(news_md_content)
        github_news_path.write_text(github_news_content)

        merged = merge_news_files(news_path, github_news_path)

        # Extract dependencies section
        deps_start = merged.find("### Dependencies")
        assert deps_start != -1, "Dependencies section not found"

        # Find the next section or end of file
        deps_section = merged[deps_start:]
        next_section = deps_section.find("\n### ", 1)
        if next_section != -1:
            deps_section = deps_section[:next_section]

        # Extract dependency lines
        deps_lines = [line for line in deps_section.split("\n") if line.startswith("- ")]

        # Expected: sorted unique list of all dependencies
        expected_deps = [
            "- Ace 1.43.5",
            "- Connect 2024.11.0",
            "- Pandoc 3.1.1",
            "- Quarto 1.8.26",
            "- RSPM 2024.12.0"
        ]

        assert deps_lines == expected_deps, f"Dependencies not sorted/unique.\nGot: {deps_lines}\nExpected: {expected_deps}"

    def test_merge_skips_empty_product_subsections(self, tmp_path):
        """Test that empty product subsections are not included in output."""
        news_path = tmp_path / "NEWS.md"
        github_news_path = tmp_path / ".github" / "NEWS.md"
        github_news_path.parent.mkdir(parents=True)

        # Only RStudio has content
        news_md_content = """## RStudio 2026.04.0 "Globemaster Allium" Release Notes

### New
- RStudio Feature 1

### Fixed
- RStudio Fix 1

### Upgrade Instructions

### Dependencies
- Ace 1.43.5
"""

        # Workbench file is essentially empty
        github_news_content = """## Posit Workbench 2026.04.0 "Globemaster Allium" Release Notes

### New
-

### Fixed
-

### Upgrade Instructions

### Dependencies
-"""

        news_path.write_text(news_md_content)
        github_news_path.write_text(github_news_content)

        merged = merge_news_files(news_path, github_news_path)

        # Should have RStudio content
        assert "#### RStudio" in merged
        assert "- RStudio Feature 1" in merged

        # Should NOT have empty Posit Workbench subsections
        # If Workbench has no content, it shouldn't appear in the merged file
        assert merged.count("#### Posit Workbench") == 0

        # Should have sections with content
        assert "### New" in merged
        assert "### Fixed" in merged
        assert "### Dependencies" in merged

        # Should not have empty Upgrade Instructions section
        assert "### Upgrade Instructions" not in merged

    def test_merge_only_news_md(self, tmp_path):
        news_path = tmp_path / "NEWS.md"
        github_news_path = tmp_path / ".github" / "NEWS.md"
        github_news_path.parent.mkdir(parents=True)

        news_path.write_text(SAMPLE_NEWS_MD)
        github_news_path.write_text("")

        merged = merge_news_files(news_path, github_news_path)
        assert merged == SAMPLE_NEWS_MD

    def test_merge_only_github_news(self, tmp_path):
        news_path = tmp_path / "NEWS.md"
        github_news_path = tmp_path / ".github" / "NEWS.md"
        github_news_path.parent.mkdir(parents=True)

        news_path.write_text("")
        github_news_path.write_text(SAMPLE_GITHUB_NEWS)

        merged = merge_news_files(news_path, github_news_path)
        assert merged == SAMPLE_GITHUB_NEWS

    def test_merge_nonexistent_files(self, tmp_path):
        news_path = tmp_path / "NEWS.md"
        github_news_path = tmp_path / ".github" / "NEWS.md"

        merged = merge_news_files(news_path, github_news_path)
        assert merged == ""


class TestCreateMergedNewsFile:
    def test_create_merged_file(self, tmp_path):
        # Setup
        news_path = tmp_path / "NEWS.md"
        github_news_path = tmp_path / ".github" / "NEWS.md"
        github_news_path.parent.mkdir(parents=True)

        news_path.write_text(SAMPLE_NEWS_MD)
        github_news_path.write_text(SAMPLE_GITHUB_NEWS)

        # Execute
        success, message = create_merged_news_file(
            "2026.04.0",
            "globemaster-allium",
            tmp_path
        )

        # Verify
        assert success is True
        assert "NEWS-2026.04.0-globemaster-allium.md" in message

        output_file = tmp_path / "version" / "news" / "NEWS-2026.04.0-globemaster-allium.md"
        assert output_file.exists()
        content = output_file.read_text()
        assert "Globemaster Allium" in content

    def test_create_merged_file_empty_news(self, tmp_path):
        # Setup
        news_path = tmp_path / "NEWS.md"
        github_news_path = tmp_path / ".github" / "NEWS.md"
        github_news_path.parent.mkdir(parents=True)

        news_path.write_text("")
        github_news_path.write_text("")

        # Execute
        success, message = create_merged_news_file(
            "2026.04.0",
            "globemaster-allium",
            tmp_path
        )

        # Verify
        assert success is False
        assert "empty" in message.lower()


class TestResetNewsFiles:
    def test_reset_files(self, tmp_path):
        # Setup
        news_path = tmp_path / "NEWS.md"
        github_news_path = tmp_path / ".github" / "NEWS.md"
        github_news_path.parent.mkdir(parents=True)

        news_path.write_text(SAMPLE_NEWS_MD)
        github_news_path.write_text(SAMPLE_GITHUB_NEWS)

        original_news_content = news_path.read_text()

        # Execute
        success, message = reset_news_files("2026.04.0", tmp_path)

        # Verify
        assert success is True
        assert "2026.04.0" in message

        news_content = news_path.read_text()
        assert news_content == original_news_content

        github_news_content = github_news_path.read_text()
        assert "## Posit Workbench 2026.04.0" in github_news_content
        assert "Globemaster Allium" in github_news_content
        assert "### New" in github_news_content
        assert "#### RStudio" not in github_news_content  # Simplified format has no product subsections

    def test_reset_files_no_codename(self, tmp_path):
        # Setup
        news_path = tmp_path / "NEWS.md"
        github_news_path = tmp_path / ".github" / "NEWS.md"
        github_news_path.parent.mkdir(parents=True)

        news_path.write_text("Invalid content")
        github_news_path.write_text("")

        # Execute
        success, message = reset_news_files("2026.04.0", tmp_path)

        # Verify
        assert success is False
        assert "codename" in message.lower()


if __name__ == "__main__":
    pytest.main([__file__, "-v"])
