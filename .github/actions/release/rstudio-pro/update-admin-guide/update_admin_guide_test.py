#!/usr/bin/env python3
"""Tests for update_admin_guide.py"""

import pytest
from pathlib import Path
from update_admin_guide import (
    short_version,
    file_version,
    insert_before,
    extract_upgrade_instructions,
    update_upgrade_procedures,
    update_slurm_integration,
    update_admin_guide,
    UPGRADE_PROCEDURES_MARKER,
)


SAMPLE_UPGRADE_PROCEDURES = """---
title: "Upgrade Procedures"
---

## Introduction

Some introduction text.

<!--# Do not delete this comment: Automatic Release Scripts add upgrade steps here -->

::: {.callout-note collapse="true" appearance="simple"}
## 2026.01.0
Some existing upgrade steps
:::
"""


SAMPLE_SLURM_INTEGRATION = """---
title: "Slurm Integration"
---

## Setup

```bash
export PWB_VERSION=2026.01.0-392.pro5
```

Other content here.
"""


SAMPLE_NEWS_WITH_UPGRADE = """## RStudio 2026.04.0 "Globemaster Allium" Release Notes

### New

#### RStudio
- Feature 1

#### Posit Workbench
- Workbench feature 1

### Fixed

#### RStudio
- Fix 1

#### Posit Workbench
- Workbench fix 1

### Upgrade Instructions

#### Posit Workbench

With this release, important changes are being made. The upgrade process will automatically back up configuration files.

During package upgrade, the following files will be backed up:

- `/etc/rstudio/positron.conf` as `/etc/rstudio/positron.conf.bak`

After completing the upgrade, review the backed up files.

### Dependencies
- Ace 1.43.5
"""


SAMPLE_NEWS_WITHOUT_UPGRADE = """## RStudio 2026.04.0 "Globemaster Allium" Release Notes

### New

#### RStudio
- Feature 1

### Fixed

#### RStudio
- Fix 1

### Upgrade Instructions

### Dependencies
- Ace 1.43.5
"""


SAMPLE_NEWS_EMPTY_UPGRADE = """## RStudio 2026.04.0 "Globemaster Allium" Release Notes

### New

#### RStudio
- Feature 1

### Upgrade Instructions

#### Posit Workbench
-

### Dependencies
- Ace 1.43.5
"""


class TestShortVersion:
    def test_with_pro_suffix(self):
        assert short_version("2026.01.0+392.pro5") == "2026.01.0"

    def test_with_build_number(self):
        assert short_version("2026.01.0+392") == "2026.01.0"

    def test_simple_version(self):
        assert short_version("2026.01.0") == "2026.01.0"


class TestFileVersion:
    def test_replaces_plus_with_dash(self):
        assert file_version("2026.01.0+392.pro5") == "2026.01.0-392.pro5"

    def test_no_plus(self):
        assert file_version("2026.01.0") == "2026.01.0"


class TestInsertBefore:
    def test_insert_before_marker(self):
        content = "Hello MARKER World"
        result = insert_before(content, "MARKER", "INSERTED ")
        assert result == "Hello INSERTED MARKER World"

    def test_marker_at_start(self):
        content = "MARKER World"
        result = insert_before(content, "MARKER", "INSERTED ")
        assert result == "INSERTED MARKER World"

    def test_marker_not_found(self):
        content = "Hello World"
        with pytest.raises(ValueError, match="Marker not found"):
            insert_before(content, "MISSING", "INSERTED ")


class TestExtractUpgradeInstructions:
    def test_extract_with_content(self):
        result = extract_upgrade_instructions(SAMPLE_NEWS_WITH_UPGRADE)
        assert result is not None
        assert "important changes are being made" in result
        assert "/etc/rstudio/positron.conf" in result

    def test_extract_empty_section(self):
        result = extract_upgrade_instructions(SAMPLE_NEWS_WITHOUT_UPGRADE)
        assert result is None

    def test_extract_placeholder_dash(self):
        result = extract_upgrade_instructions(SAMPLE_NEWS_EMPTY_UPGRADE)
        assert result is None

    def test_extract_no_section(self):
        news_no_upgrade = """## Release Notes

### New
- Feature 1

### Dependencies
- Dep 1
"""
        result = extract_upgrade_instructions(news_no_upgrade)
        assert result is None

    def test_extract_only_posit_workbench_section(self):
        """Ensure we only extract Posit Workbench content, not other products."""
        news_with_multiple_products = """## Release Notes

### Upgrade Instructions

#### RStudio

RStudio-specific upgrade content that should NOT be extracted.

#### Posit Workbench

This is the Workbench upgrade content that SHOULD be extracted.

### Dependencies
- Dep 1
"""
        result = extract_upgrade_instructions(news_with_multiple_products)
        assert result is not None
        assert "Workbench upgrade content that SHOULD be extracted" in result
        assert "RStudio-specific" not in result


class TestUpdateUpgradeProcedures:
    def test_insert_with_upgrade_instructions(self, tmp_path):
        # Setup upgrade procedures file
        docs_dir = tmp_path / "docs" / "server" / "admin" / "upgrade"
        docs_dir.mkdir(parents=True)
        upgrade_file = docs_dir / "upgrade.qmd"
        upgrade_file.write_text(SAMPLE_UPGRADE_PROCEDURES)

        # Setup NEWS file with upgrade instructions
        news_dir = tmp_path / "version" / "news"
        news_dir.mkdir(parents=True)
        news_file = news_dir / "NEWS-2026.04.0-globemaster-allium.md"
        news_file.write_text(SAMPLE_NEWS_WITH_UPGRADE)

        # Execute
        success, message = update_upgrade_procedures(
            "2026.04.0+500.pro3",
            "globemaster-allium",
            tmp_path
        )

        # Verify
        assert success is True
        assert "Updated" in message

        content = upgrade_file.read_text()
        assert "## 2026.04.0" in content
        assert "important changes are being made" in content
        assert UPGRADE_PROCEDURES_MARKER in content

    def test_skip_when_no_upgrade_instructions(self, tmp_path):
        # Setup upgrade procedures file
        docs_dir = tmp_path / "docs" / "server" / "admin" / "upgrade"
        docs_dir.mkdir(parents=True)
        upgrade_file = docs_dir / "upgrade.qmd"
        upgrade_file.write_text(SAMPLE_UPGRADE_PROCEDURES)

        # Setup NEWS file without upgrade instructions
        news_dir = tmp_path / "version" / "news"
        news_dir.mkdir(parents=True)
        news_file = news_dir / "NEWS-2026.04.0-globemaster-allium.md"
        news_file.write_text(SAMPLE_NEWS_WITHOUT_UPGRADE)

        # Execute
        success, message = update_upgrade_procedures(
            "2026.04.0+500.pro3",
            "globemaster-allium",
            tmp_path
        )

        # Verify - should succeed but skip
        assert success is True
        assert "skipping" in message.lower()

        # File should be unchanged
        content = upgrade_file.read_text()
        assert "## 2026.04.0" not in content

    def test_skip_when_news_file_missing(self, tmp_path):
        # Setup upgrade procedures file only (no NEWS file)
        docs_dir = tmp_path / "docs" / "server" / "admin" / "upgrade"
        docs_dir.mkdir(parents=True)
        upgrade_file = docs_dir / "upgrade.qmd"
        upgrade_file.write_text(SAMPLE_UPGRADE_PROCEDURES)

        # Execute
        success, message = update_upgrade_procedures(
            "2026.04.0+500.pro3",
            "globemaster-allium",
            tmp_path
        )

        # Verify - should succeed but skip
        assert success is True
        assert "skipping" in message.lower()


class TestUpdateSlurmIntegration:
    def test_update_pwb_version(self, tmp_path):
        # Setup
        docs_dir = tmp_path / "docs" / "server" / "admin" / "integration"
        docs_dir.mkdir(parents=True)

        slurm_file = docs_dir / "launcher-slurm.qmd"
        slurm_file.write_text(SAMPLE_SLURM_INTEGRATION)

        # Execute
        success, message = update_slurm_integration(
            "2026.04.0+500.pro3",
            tmp_path
        )

        # Verify
        assert success is True
        assert "PWB_VERSION=2026.04.0-500.pro3" in message

        content = slurm_file.read_text()
        assert "export PWB_VERSION=2026.04.0-500.pro3" in content
        # Old version should be replaced
        assert "2026.01.0-392.pro5" not in content

    def test_file_not_found(self, tmp_path):
        success, message = update_slurm_integration(
            "2026.04.0+500.pro3",
            tmp_path
        )

        assert success is False
        assert "not found" in message

    def test_pwb_version_not_found(self, tmp_path):
        # Setup file without PWB_VERSION line
        docs_dir = tmp_path / "docs" / "server" / "admin" / "integration"
        docs_dir.mkdir(parents=True)

        slurm_file = docs_dir / "launcher-slurm.qmd"
        slurm_file.write_text("No PWB_VERSION here")

        # Execute
        success, message = update_slurm_integration(
            "2026.04.0+500.pro3",
            tmp_path
        )

        # Verify
        assert success is False
        assert "PWB_VERSION line not found" in message


class TestUpdateAdminGuide:
    def test_update_all_files(self, tmp_path):
        # Setup upgrade procedures
        upgrade_dir = tmp_path / "docs" / "server" / "admin" / "upgrade"
        upgrade_dir.mkdir(parents=True)
        (upgrade_dir / "upgrade.qmd").write_text(SAMPLE_UPGRADE_PROCEDURES)

        # Setup slurm integration
        integration_dir = tmp_path / "docs" / "server" / "admin" / "integration"
        integration_dir.mkdir(parents=True)
        (integration_dir / "launcher-slurm.qmd").write_text(SAMPLE_SLURM_INTEGRATION)

        # Setup NEWS file
        news_dir = tmp_path / "version" / "news"
        news_dir.mkdir(parents=True)
        (news_dir / "NEWS-2026.04.0-globemaster-allium.md").write_text(SAMPLE_NEWS_WITH_UPGRADE)

        # Execute
        success, message = update_admin_guide(
            "2026.04.0+500",
            "2026.04.0+500.pro3",
            "globemaster-allium",
            repo_root=tmp_path
        )

        # Verify
        assert success is True
        assert "PWB_VERSION" in message

    def test_repo_not_exists(self):
        success, message = update_admin_guide(
            "2026.04.0+500",
            "2026.04.0+500.pro3",
            "globemaster-allium",
            repo_root=Path("/nonexistent/path")
        )

        assert success is False
        assert "does not exist" in message


if __name__ == "__main__":
    pytest.main([__file__, "-v"])
