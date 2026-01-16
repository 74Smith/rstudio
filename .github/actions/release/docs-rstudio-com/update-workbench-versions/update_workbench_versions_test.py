#!/usr/bin/env python3
import pytest
import tempfile
import os
import sys
from datetime import datetime, timedelta
from pathlib import Path

# Add parent directory to path for imports when running as a script
sys.path.insert(0, str(Path(__file__).resolve().parent))
from update_workbench_versions import (
    TableDate,
    validate_file,
    process_date_lines,
    EXPECTED_HEADER,
    EXPECTED_SEPARATOR,
    EXPECTED_FOOTER,
)


class TestTableDate:
    def test_from_version_calculations(self):
        test_cases = [
            ('2025.01', 'July 31, 2026'),
            ('2025.02', 'August 31, 2026'),
            ('2024.12', 'June 30, 2026'),
            ('2026.06', 'December 31, 2027'),
        ]
        for version, expected_date in test_cases:
            td = TableDate.from_version(version)
            assert td.expiration == expected_date, f"Version {version} failed"

    def test_from_version_full_format(self):
        # Full format: YYYY.MM.0+123.pro5
        td = TableDate.from_version('2026.01.0+392.pro5')
        assert td.version == '2026.01'
        assert td.expiration == 'July 31, 2027'

        # Another full format example
        td2 = TableDate.from_version('2025.12.1+500.pro2')
        assert td2.version == '2025.12'

    def test_from_version_invalid_format(self):
        invalid_versions = ['2025', '25.01', '2025.1', 'invalid', '2025.13']
        for version in invalid_versions:
            with pytest.raises(ValueError):
                TableDate.from_version(version)

    def test_from_line(self):
        line = '| 2026.01            | July 31, 2027     |'
        td = TableDate.from_line(line)
        assert td.version == '2026.01'
        assert td.expiration == 'July 31, 2027'

    def test_to_line(self):
        td = TableDate('2026.01', 'July 31, 2027')
        line = td.to_line()
        assert line == '| 2026.01            | July 31, 2027     |'
        assert line.startswith('|')
        assert line.endswith('|')

    def test_is_date_expired_future(self):
        future_date = (datetime.now() + timedelta(days=365)).strftime("%B %d, %Y")
        td = TableDate('2026.01', future_date)
        assert td.is_date_expired() is False

    def test_is_date_expired_past(self):
        past_date = (datetime.now() - timedelta(days=365)).strftime("%B %d, %Y")
        td = TableDate('2023.01', past_date)
        assert td.is_date_expired() is True

    def test_str_representation(self):
        td = TableDate('2026.01', 'July 31, 2027')
        assert str(td) == '2026.01 (supported until July 31, 2027)'

    def test_roundtrip_line_conversion(self):
        original = TableDate('2026.01', 'July 31, 2027')
        line = original.to_line()
        parsed = TableDate.from_line(line)
        assert parsed.version == original.version
        assert parsed.expiration == original.expiration


class TestValidateFile:
    """Test the validate_file function."""

    def test_validate_valid_file(self):
        """Test that valid files pass validation."""
        lines = [
            "| Supported Version  | Supported Until   |",
            "|--------------------|-------------------|",
            "| 2025.09            | March 31, 2027    |",
            ": {.striped .hover}"
        ]
        # Should not raise
        validate_file(lines)

    def test_validate_multiple_data_rows(self):
        """Test validation with multiple data rows."""
        lines = [
            "| Supported Version  | Supported Until   |",
            "|--------------------|-------------------|",
            "| 2026.01            | July 31, 2027     |",
            "| 2025.09            | March 31, 2027    |",
            "| 2025.05            | November 30, 2026 |",
            ": {.striped .hover}"
        ]
        validate_file(lines)

    def test_validate_file_too_short(self):
        """Test that files with too few lines are rejected."""
        lines = [
            "| Supported Version  | Supported Until   |",
            "|--------------------|-------------------|"
        ]
        with pytest.raises(ValueError, match="File is too short"):
            validate_file(lines)

    def test_validate_invalid_header(self):
        """Test that invalid headers are rejected."""
        lines = [
            "| Wrong Header       | Wrong             |",
            "|--------------------|-------------------|",
            "| 2025.09            | March 31, 2027    |",
            ": {.striped .hover}"
        ]
        with pytest.raises(ValueError, match="Header mismatch"):
            validate_file(lines)

    def test_validate_invalid_separator(self):
        """Test that invalid separators are rejected."""
        lines = [
            "| Supported Version  | Supported Until   |",
            "|----|----|",
            "| 2025.09            | March 31, 2027    |",
            ": {.striped .hover}"
        ]
        with pytest.raises(ValueError, match="Separator mismatch"):
            validate_file(lines)

    def test_validate_invalid_footer(self):
        """Test that invalid footers are rejected."""
        lines = [
            "| Supported Version  | Supported Until   |",
            "|--------------------|-------------------|",
            "| 2025.09            | March 31, 2027    |",
            ": wrong footer"
        ]
        with pytest.raises(ValueError, match="Footer mismatch"):
            validate_file(lines)

    def test_validate_invalid_data_line_format(self):
        """Test that malformed data lines are rejected."""
        lines = [
            "| Supported Version  | Supported Until   |",
            "|--------------------|-------------------|",
            "| invalid line format only one column |",
            ": {.striped .hover}"
        ]
        with pytest.raises(ValueError, match="does not match expected format"):
            validate_file(lines)

    def test_validate_invalid_version_format(self):
        """Test that invalid version formats are rejected."""
        lines = [
            "| Supported Version  | Supported Until   |",
            "|--------------------|-------------------|",
            "| 25.01              | March 31, 2027    |",
            ": {.striped .hover}"
        ]
        with pytest.raises(ValueError, match="does not match expected format"):
            validate_file(lines)


class TestProcessDateLines:
    """Test the process_date_lines function."""

    def test_adds_new_version_at_top(self):
        """Test that new version is added to the beginning."""
        lines = [
            '| 2025.09            | March 31, 2027    |',
            '| 2025.05            | November 30, 2026 |'
        ]
        new_version = TableDate.from_version('2026.01')
        result = process_date_lines(lines, new_version)

        assert len(result) == 3
        assert result[0].version == '2026.01'
        assert result[0].expiration == 'July 31, 2027'

    def test_preserves_order(self):
        """Test that existing versions maintain their order."""
        lines = [
            '| 2025.09            | March 31, 2027    |',
            '| 2025.05            | November 30, 2026 |',
            '| 2024.12            | June 30, 2026     |'
        ]
        new_version = TableDate.from_version('2026.01')
        result = process_date_lines(lines, new_version)

        assert result[0].version == '2026.01'
        assert result[1].version == '2025.09'
        assert result[2].version == '2025.05'
        assert result[3].version == '2024.12'

    def test_removes_expired_versions(self):
        """Test that expired versions are filtered out."""
        past_date = (datetime.now() - timedelta(days=365)).strftime("%B %d, %Y")
        lines = [
            '| 2025.09            | March 31, 2027    |',
            f'| 2023.01            | {past_date:<17} |'
        ]
        new_version = TableDate.from_version('2026.01')
        result = process_date_lines(lines, new_version)

        # Should only have new version and 2025.09 (expired removed)
        assert len(result) == 2
        assert result[0].version == '2026.01'
        assert result[1].version == '2025.09'
        # Verify expired version is not present
        assert not any(td.version == '2023.01' for td in result)

    def test_removes_multiple_expired_versions(self):
        """Test that multiple expired versions are all removed."""
        past_date1 = (datetime.now() - timedelta(days=365)).strftime("%B %d, %Y")
        past_date2 = (datetime.now() - timedelta(days=730)).strftime("%B %d, %Y")
        lines = [
            '| 2025.09            | March 31, 2027    |',
            f'| 2023.01            | {past_date1:<17} |',
            f'| 2022.01            | {past_date2:<17} |'
        ]
        new_version = TableDate.from_version('2026.01')
        result = process_date_lines(lines, new_version)

        assert len(result) == 2
        assert result[0].version == '2026.01'
        assert result[1].version == '2025.09'

    def test_returns_table_date_objects(self):
        """Test that result contains TableDate objects."""
        lines = ['| 2025.09            | March 31, 2027    |']
        new_version = TableDate.from_version('2026.01')
        result = process_date_lines(lines, new_version)

        assert all(isinstance(td, TableDate) for td in result)


class TestIntegration:
    """Integration tests for complete workflows."""

    def test_full_update_workflow(self):
        """Test complete workflow from reading to writing."""
        sample_content = """| Supported Version  | Supported Until   |
|--------------------|-------------------|
| 2025.09            | March 31, 2027    |
| 2025.05            | November 30, 2026 |
: {.striped .hover}
"""

        with tempfile.NamedTemporaryFile(mode='w', suffix='.md', delete=False) as f:
            f.write(sample_content)
            temp_path = f.name

        try:
            # Read and validate
            with open(temp_path, 'r') as f:
                lines = [line.rstrip('\n') for line in f.readlines()]

            validate_file(lines)

            # Process
            new_version = TableDate.from_version('2026.01')
            date_lines = lines[2:-1]
            new_data_lines = process_date_lines(date_lines, new_version)

            # Build output
            output_contents = [EXPECTED_HEADER, EXPECTED_SEPARATOR]
            for line in new_data_lines:
                output_contents.append(line.to_line())
            output_contents.append(EXPECTED_FOOTER)

            # Write
            joined_output = '\n'.join(output_contents)
            with open(temp_path, 'w') as f:
                f.write(joined_output + '\n')

            # Verify
            with open(temp_path, 'r') as f:
                final_content = f.read()

            assert '2026.01' in final_content
            assert 'July 31, 2027' in final_content
            assert final_content.endswith('\n')
            assert EXPECTED_HEADER in final_content
            assert EXPECTED_FOOTER in final_content

        finally:
            os.unlink(temp_path)

    def test_handles_expired_version_removal(self):
        """Test that expired versions are removed in full workflow."""
        past_date = (datetime.now() - timedelta(days=365)).strftime("%B %d, %Y")
        sample_content = f"""| Supported Version  | Supported Until   |
|--------------------|-------------------|
| 2025.09            | March 31, 2027    |
| 2023.01            | {past_date:<17} |
: {{.striped .hover}}
"""

        with tempfile.NamedTemporaryFile(mode='w', suffix='.md', delete=False) as f:
            f.write(sample_content)
            temp_path = f.name

        try:
            with open(temp_path, 'r') as f:
                lines = [line.rstrip('\n') for line in f.readlines()]

            validate_file(lines)
            new_version = TableDate.from_version('2026.01')
            date_lines = lines[2:-1]
            new_data_lines = process_date_lines(date_lines, new_version)

            output_contents = [EXPECTED_HEADER, EXPECTED_SEPARATOR]
            for line in new_data_lines:
                output_contents.append(line.to_line())
            output_contents.append(EXPECTED_FOOTER)

            joined_output = '\n'.join(output_contents)
            with open(temp_path, 'w') as f:
                f.write(joined_output + '\n')

            with open(temp_path, 'r') as f:
                final_content = f.read()

            # New version should be present
            assert '2026.01' in final_content
            # Expired version should be removed
            assert '2023.01' not in final_content

        finally:
            os.unlink(temp_path)


if __name__ == '__main__':
    pytest.main([__file__, '-v'])
