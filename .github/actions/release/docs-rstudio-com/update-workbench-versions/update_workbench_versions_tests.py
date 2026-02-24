#!/usr/bin/env python3
import json
import subprocess
import base64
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
    CANONICAL_HEADER,
    CANONICAL_SEPARATOR,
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

    def test_validate_with_blank_line_before_footer(self):
        """Test that a blank line between last data row and footer is accepted."""
        lines = [
            "| Supported Version  | Supported Until   |",
            "|--------------------|-------------------|",
            "| 2025.09            | March 31, 2027    |",
            "",
            ": {.striped .hover}"
        ]
        validate_file(lines)

    def test_validate_with_blank_lines_between_rows(self):
        """Test that blank lines between data rows are accepted."""
        lines = [
            "| Supported Version  | Supported Until   |",
            "|--------------------|-------------------|",
            "| 2026.01            | July 31, 2027     |",
            "",
            "| 2025.09            | March 31, 2027    |",
            "",
            "| 2025.05            | November 30, 2026 |",
            ": {.striped .hover}"
        ]
        validate_file(lines)

    def test_validate_spaced_separator(self):
        """Test that separators with spaces (e.g. '| --- | --- |') pass."""
        lines = [
            "| Supported Version | Supported Until   |",
            "| ----------------- | ----------------- |",
            "| 2025.09           | March 31, 2027    |",
            ": {.striped .hover}"
        ]
        validate_file(lines)

    def test_validate_mixed_header_spacing(self):
        """Test that headers with varying whitespace pass."""
        lines = [
            "|Supported Version|Supported Until|",
            "|-----------------|---------------|",
            "| 2025.09         | March 31, 2027|",
            ": {.striped .hover}"
        ]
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

    def test_skips_duplicate_version(self):
        """Test that an existing version is not duplicated."""
        lines = [
            '| 2026.01            | July 31, 2027     |',
            '| 2025.09            | March 31, 2027    |',
        ]
        new_version = TableDate.from_version('2026.01')
        result = process_date_lines(lines, new_version)

        assert len(result) == 2
        versions = [td.version for td in result]
        assert versions.count('2026.01') == 1
        assert result[0].version == '2026.01'
        assert result[1].version == '2025.09'

    def test_idempotent_output(self):
        """Test that running twice with the same version gives identical results."""
        lines = [
            '| 2025.09            | March 31, 2027    |',
            '| 2025.05            | November 30, 2026 |',
        ]
        new_version = TableDate.from_version('2026.01')

        first_result = process_date_lines(lines, new_version)
        second_input = [td.to_line() for td in first_result]
        second_result = process_date_lines(second_input, new_version)

        assert len(first_result) == len(second_result)
        for a, b in zip(first_result, second_result):
            assert a.version == b.version
            assert a.expiration == b.expiration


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
            output_contents = [CANONICAL_HEADER, CANONICAL_SEPARATOR]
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
            assert CANONICAL_HEADER in final_content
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

            output_contents = [CANONICAL_HEADER, CANONICAL_SEPARATOR]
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


    def test_idempotent_full_workflow(self):
        """Test that running the full workflow twice produces identical output."""
        sample_content = """| Supported Version  | Supported Until   |
|--------------------|-------------------|
| 2025.09            | March 31, 2027    |
| 2025.05            | November 30, 2026 |
: {.striped .hover}
"""

        def run_workflow(path, version):
            with open(path, 'r') as f:
                lines = [line.rstrip('\n') for line in f.readlines()]
            validate_file(lines)
            new_version = TableDate.from_version(version)
            date_lines = [line for line in lines[2:-1] if line.strip()]
            new_data_lines = process_date_lines(date_lines, new_version)
            output_contents = [CANONICAL_HEADER, CANONICAL_SEPARATOR]
            for line in new_data_lines:
                output_contents.append(line.to_line())
            output_contents.append(EXPECTED_FOOTER)
            joined_output = '\n'.join(output_contents)
            with open(path, 'w') as f:
                f.write(joined_output + '\n')

        with tempfile.NamedTemporaryFile(mode='w', suffix='.md', delete=False) as f:
            f.write(sample_content)
            temp_path = f.name

        try:
            run_workflow(temp_path, '2026.01')
            with open(temp_path, 'r') as f:
                first_output = f.read()

            run_workflow(temp_path, '2026.01')
            with open(temp_path, 'r') as f:
                second_output = f.read()

            assert first_output == second_output
            assert first_output.count('2026.01') == 1

        finally:
            os.unlink(temp_path)

    def test_full_update_workflow_with_blank_lines(self):
        """Test complete workflow when input file has blank lines."""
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
            with open(temp_path, 'r') as f:
                lines = [line.rstrip('\n') for line in f.readlines()]

            validate_file(lines)

            new_version = TableDate.from_version('2026.01')
            date_lines = [line for line in lines[2:-1] if line.strip()]
            new_data_lines = process_date_lines(date_lines, new_version)

            output_contents = [CANONICAL_HEADER, CANONICAL_SEPARATOR]
            for line in new_data_lines:
                output_contents.append(line.to_line())
            output_contents.append(EXPECTED_FOOTER)

            joined_output = '\n'.join(output_contents)
            with open(temp_path, 'w') as f:
                f.write(joined_output + '\n')

            with open(temp_path, 'r') as f:
                final_content = f.read()

            assert '2026.01' in final_content
            assert '2025.09' in final_content
            assert '2025.05' in final_content
            assert CANONICAL_HEADER in final_content
            assert EXPECTED_FOOTER in final_content
            # Output should not contain blank lines
            output_lines = final_content.strip().split('\n')
            assert all(line.strip() for line in output_lines)

        finally:
            os.unlink(temp_path)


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


_REAL_FILE_PATH = '_snippets/supported-vers-tables/rstudio.md'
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

    def test_validate_real_file(self):
        """The real file must pass validation."""
        assert _real_file_content is not None
        lines = [
            line.rstrip('\n')
            for line in _real_file_content.splitlines(keepends=True)
        ]
        validate_file(lines)

    def test_parse_all_data_rows(self):
        """Every data row in the real file must parse into a TableDate."""
        assert _real_file_content is not None
        lines = _real_file_content.strip().splitlines()
        data_lines = [l for l in lines[2:] if l.strip() and l != EXPECTED_FOOTER]
        assert len(data_lines) > 0, "Expected at least one data row"

        for line in data_lines:
            td = TableDate.from_line(line)
            assert td.version, f"Failed to parse version from: {line}"
            assert td.expiration, f"Failed to parse date from: {line}"

    def test_update_against_real_file(self):
        """Run the full update workflow against the real file content."""
        assert _real_file_content is not None
        lines = [
            line.rstrip('\n')
            for line in _real_file_content.splitlines(keepends=True)
        ]
        validate_file(lines)

        new_version = TableDate.from_version('2099.01')
        date_lines = [l for l in lines[2:-1] if l.strip()]
        new_data_lines = process_date_lines(date_lines, new_version)

        output_contents = [CANONICAL_HEADER, CANONICAL_SEPARATOR]
        for td in new_data_lines:
            output_contents.append(td.to_line())
        output_contents.append(EXPECTED_FOOTER)

        joined = '\n'.join(output_contents)

        # Re-validate the output we produced
        output_lines = joined.splitlines()
        validate_file(output_lines)

        assert '2099.01' in joined
        assert joined.startswith(CANONICAL_HEADER)

    def test_idempotent_against_real_file(self):
        """Updating the real file twice with the same version is idempotent."""
        assert _real_file_content is not None
        content: str = _real_file_content

        def run_once(text: str, version: str) -> str:
            lines = text.strip().splitlines()
            validate_file(lines)
            new_ver = TableDate.from_version(version)
            date_lines = [l for l in lines[2:-1] if l.strip()]
            new_data = process_date_lines(date_lines, new_ver)
            out = [CANONICAL_HEADER, CANONICAL_SEPARATOR]
            for td in new_data:
                out.append(td.to_line())
            out.append(EXPECTED_FOOTER)
            return '\n'.join(out) + '\n'

        first = run_once(content, '2099.01')
        second = run_once(first, '2099.01')
        assert first == second


if __name__ == '__main__':
    pytest.main([__file__, '-v'])
