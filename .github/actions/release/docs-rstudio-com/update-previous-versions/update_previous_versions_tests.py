#!/usr/bin/env python3
import pytest
import tempfile
import os
import sys
from pathlib import Path

# Add parent directory to path for imports when running as a script
sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from version_utils import parse_pro_version
from update_previous_versions import insert_after_marker, MARKER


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
            version_parts = parse_pro_version('2026.01.0+392.pro5')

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


if __name__ == '__main__':
    pytest.main([__file__, '-v'])
