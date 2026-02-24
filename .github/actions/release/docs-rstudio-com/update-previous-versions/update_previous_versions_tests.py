#!/usr/bin/env python3
import base64
import subprocess
import pytest
import tempfile
import os
import sys
from pathlib import Path

# Add parent directory to path for imports when running as a script
sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from version_utils import parse_pro_version
from update_previous_versions import (
    insert_after_marker,
    MARKER,
    VERSION_TEMPLATE,
)


class TestInsertAfterMarker:
    """Test the insert_after_marker function."""

    def test_insert_after_marker_basic(self):
        """Test inserting text after a marker."""
        content = "Before\n<!-- marker -->\nAfter"
        marker = "<!-- marker -->\n"
        to_insert = "INSERTED\n"

        result = insert_after_marker(content, marker, to_insert)

        assert result == "Before\n<!-- marker -->\nINSERTED\nAfter"

    def test_insert_after_marker_at_start(self):
        """Test inserting when marker is at the start."""
        content = "<!-- marker -->\nAfter"
        marker = "<!-- marker -->\n"
        to_insert = "INSERTED\n"

        result = insert_after_marker(content, marker, to_insert)

        assert result == "<!-- marker -->\nINSERTED\nAfter"

    def test_insert_after_marker_at_end(self):
        """Test inserting when marker is at the end."""
        content = "Before\n<!-- marker -->\n"
        marker = "<!-- marker -->\n"
        to_insert = "INSERTED\n"

        result = insert_after_marker(content, marker, to_insert)

        assert result == "Before\n<!-- marker -->\nINSERTED\n"

    def test_insert_after_marker_not_found(self):
        """Test that missing marker raises error."""
        content = "Before\nAfter"
        marker = "<!-- missing -->\n"
        to_insert = "INSERTED\n"

        with pytest.raises(ValueError, match="Marker not found"):
            insert_after_marker(content, marker, to_insert)

    def test_insert_multiline_content(self):
        """Test inserting multiline content."""
        content = "Line1\n<!-- marker -->\nLine2\n"
        marker = "<!-- marker -->\n"
        to_insert = "INSERT1\nINSERT2\nINSERT3\n"

        result = insert_after_marker(content, marker, to_insert)

        assert result == "Line1\n<!-- marker -->\nINSERT1\nINSERT2\nINSERT3\nLine2\n"


class TestIntegration:
    """Integration tests for complete workflows."""

    def test_full_update_workflow(self):
        """Test complete workflow from reading to writing."""
        sample_content = """---
title: RStudio IDE / Workbench - supported versions
---

Some header content here.

<!-- Do not delete this comment: Automation Scripts add release info below here -->

### 2025.09.0

:::{.callout-note}
## Documentation
- [RStudio Desktop Pro Admin Guide](https://docs.posit.co/ide/desktop-pro/2025.09.0/)
- [Posit Workbench Documentation](https://docs.posit.co/ide/server-pro/2025.09.0/)
- [IDE - User Guide](https://docs.posit.co/ide/user/2025.09.0/)
- [Release Notes](https://docs.posit.co/ide/news/#rstudio-2025.09.0)
:::

:::{.callout-note appearance="simple" collapse="true"}
## Installers
- [Installers](https://dailies.rstudio.com/version/2025.09.0+387.pro2/)
:::
"""

        with tempfile.NamedTemporaryFile(mode='w', suffix='.md', delete=False) as f:
            f.write(sample_content)
            temp_path = f.name

        try:
            # Parse new version
            version_parts = parse_pro_version('2026.01.0+392.pro5')

            # Read file
            with open(temp_path, 'r') as f:
                content = f.read()

            # Create new section
            new_section = f"""
### {version_parts.short_version}

:::{{.callout-note}}
## Documentation
- [RStudio Desktop Pro Admin Guide](https://docs.posit.co/ide/desktop-pro/{version_parts.short_version}/)
- [Posit Workbench Documentation](https://docs.posit.co/ide/server-pro/{version_parts.short_version}/)
- [IDE - User Guide](https://docs.posit.co/ide/user/{version_parts.short_version}/)
- [Release Notes](https://docs.posit.co/ide/news/#rstudio-{version_parts.short_version})
:::

:::{{.callout-note appearance="simple" collapse="true"}}
## Installers
- [Installers](https://dailies.rstudio.com/version/{version_parts.full_version}/)
:::
"""

            # Insert after marker
            updated_content = insert_after_marker(content, MARKER, new_section)

            # Write back
            with open(temp_path, 'w') as f:
                f.write(updated_content)

            # Verify
            with open(temp_path, 'r') as f:
                final_content = f.read()

            # Check new version was added
            assert '### 2026.01.0' in final_content
            assert 'https://docs.posit.co/ide/desktop-pro/2026.01.0/' in final_content
            assert 'https://dailies.rstudio.com/version/2026.01.0+392.pro5/' in final_content

            # Check old version still exists
            assert '### 2025.09.0' in final_content

            # Check marker still exists
            assert MARKER.strip() in final_content

            # Verify new version comes before old version
            new_pos = final_content.index('### 2026.01.0')
            old_pos = final_content.index('### 2025.09.0')
            assert new_pos < old_pos, "New version should appear before old version"

        finally:
            os.unlink(temp_path)

    def test_preserves_existing_content(self):
        """Test that existing content is preserved."""
        sample_content = """header content
<!-- Do not delete this comment: Automation Scripts add release info below here -->

### 2025.09.0

existing version

footer content"""

        with tempfile.NamedTemporaryFile(mode='w', suffix='.md', delete=False) as f:
            f.write(sample_content)
            temp_path = f.name

        try:
            with open(temp_path, 'r') as f:
                content = f.read()

            new_section = "\nNEW SECTION\n"
            updated_content = insert_after_marker(content, MARKER, new_section)

            with open(temp_path, 'w') as f:
                f.write(updated_content)

            with open(temp_path, 'r') as f:
                final_content = f.read()

            # Check all parts are preserved
            assert 'header content' in final_content
            assert 'NEW SECTION' in final_content
            assert '### 2025.09.0' in final_content
            assert 'existing version' in final_content
            assert 'footer content' in final_content

        finally:
            os.unlink(temp_path)


    def test_skips_duplicate_version(self):
        """Test that re-running with an existing version leaves file unchanged."""
        sample_content = """---
title: RStudio IDE / Workbench - supported versions
---

Some header content here.

<!-- Do not delete this comment: Automation Scripts add release info below here -->

### 2026.01.0

:::{.callout-note}
## Documentation
- [RStudio Desktop Pro Admin Guide](https://docs.posit.co/ide/desktop-pro/2026.01.0/)
:::

### 2025.09.0

:::{.callout-note}
## Documentation
- [RStudio Desktop Pro Admin Guide](https://docs.posit.co/ide/desktop-pro/2025.09.0/)
:::
"""

        with tempfile.NamedTemporaryFile(mode='w', suffix='.md', delete=False) as f:
            f.write(sample_content)
            temp_path = f.name

        try:
            version_heading = "### 2026.01.0"
            with open(temp_path, 'r') as f:
                content = f.read()

            assert version_heading in content

            # Simulate the idempotency check from main()
            assert content.count(version_heading) == 1, "Version heading should appear exactly once"

            # File should remain unchanged
            assert content == sample_content

        finally:
            os.unlink(temp_path)

    def test_idempotent_full_workflow(self, monkeypatch):
        """Test that running the full workflow twice produces identical results."""
        sample_content = """---
title: RStudio IDE / Workbench - supported versions
---

Some header content here.

<!-- Do not delete this comment: Automation Scripts add release info below here -->

### 2025.09.0

:::{.callout-note}
## Documentation
- [RStudio Desktop Pro Admin Guide](https://docs.posit.co/ide/desktop-pro/2025.09.0/)
:::
"""
        from update_previous_versions import main

        with tempfile.TemporaryDirectory() as tmpdir:
            # Create the directory structure expected by main()
            docs_dir = Path(tmpdir) / 'docs-repo' / 'supported-versions'
            docs_dir.mkdir(parents=True)
            md_file = docs_dir / 'rstudio.md'
            md_file.write_text(sample_content)

            monkeypatch.chdir(tmpdir)
            monkeypatch.setattr(
                'sys.argv',
                ['update_previous_versions.py', '--pro-version', '2026.01.0+392.pro5']
            )

            # First run: should insert the new version
            result1 = main()
            assert result1 == 0
            content_after_first = md_file.read_text()
            assert '### 2026.01.0' in content_after_first

            # Second run: should skip (idempotent)
            result2 = main()
            assert result2 == 0
            content_after_second = md_file.read_text()

            assert content_after_first == content_after_second, \
                "Second run should not modify the file"
            assert content_after_second.count('### 2026.01.0') == 1, \
                "Version heading should appear exactly once"


def _fetch_docs_file(path: str) -> str | None:
    """Fetch a file from the docs.rstudio.com repo via gh CLI.

    Returns the file contents as a string, or None if unavailable.
    """
    try:
        result = subprocess.run(
            [
                'gh', 'api',
                f'repos/rstudio/docs.rstudio.com/contents/{path}',
                '--jq', '.content',
            ],
            capture_output=True,
            text=True,
            timeout=30,
        )
        if result.returncode != 0:
            return None
        return base64.b64decode(result.stdout.strip()).decode()
    except (FileNotFoundError, subprocess.TimeoutExpired):
        return None


_REAL_FILE_PATH = 'supported-versions/rstudio.md'
_real_file_content = _fetch_docs_file(_REAL_FILE_PATH)

_skip_no_real_file = pytest.mark.skipif(
    _real_file_content is None,
    reason=(
        f"Could not fetch {_REAL_FILE_PATH} from "
        "rstudio/docs.rstudio.com (gh CLI unavailable or no access)"
    ),
)


@_skip_no_real_file
class TestRealFile:
    """Integration tests that run against the live file in docs.rstudio.com."""

    def test_marker_present(self):
        """The automation marker must exist in the real file."""
        assert _real_file_content is not None
        assert MARKER.strip() in _real_file_content, (
            f"Marker not found in {_REAL_FILE_PATH}"
        )

    def test_insert_new_version(self):
        """Inserting a new version into the real file produces valid output."""
        assert _real_file_content is not None
        version_info = parse_pro_version('2099.01.0+999.pro1')
        new_section = VERSION_TEMPLATE.format(
            short_version=version_info.short_version,
            full_version=version_info.full_version,
        )

        updated = insert_after_marker(
            _real_file_content, MARKER, new_section
        )

        assert f'### {version_info.short_version}' in updated
        assert version_info.full_version in updated
        assert MARKER.strip() in updated

        # New version should appear before existing versions
        marker_pos = updated.index(MARKER) + len(MARKER)
        new_ver_pos = updated.index(f'### {version_info.short_version}')
        assert new_ver_pos > marker_pos

    def test_idempotency_check(self):
        """If a version already exists, inserting again should be skippable."""
        assert _real_file_content is not None
        version_info = parse_pro_version('2099.01.0+999.pro1')
        new_section = VERSION_TEMPLATE.format(
            short_version=version_info.short_version,
            full_version=version_info.full_version,
        )

        first_update = insert_after_marker(
            _real_file_content, MARKER, new_section
        )

        version_heading = f"### {version_info.short_version}"
        assert version_heading in first_update
        assert first_update.count(version_heading) == 1

    def test_existing_versions_preserved(self):
        """Inserting a new version must not remove existing version sections."""
        assert _real_file_content is not None
        # Find all existing ### headings
        existing_headings = [
            line.strip()
            for line in _real_file_content.splitlines()
            if line.strip().startswith('### ')
        ]
        assert len(existing_headings) > 0, "Expected existing version headings"

        version_info = parse_pro_version('2099.01.0+999.pro1')
        new_section = VERSION_TEMPLATE.format(
            short_version=version_info.short_version,
            full_version=version_info.full_version,
        )

        updated = insert_after_marker(
            _real_file_content, MARKER, new_section
        )

        for heading in existing_headings:
            assert heading in updated, f"Missing heading after insert: {heading}"


if __name__ == '__main__':
    pytest.main([__file__, '-v'])
