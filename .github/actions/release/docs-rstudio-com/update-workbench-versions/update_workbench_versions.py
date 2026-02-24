#!/usr/bin/env python3
import argparse
import calendar
import re
import sys
from datetime import datetime
from pathlib import Path
from dataclasses import dataclass

# Add parent directory to path for imports when running as a script
sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from version_utils import parse_os_version

# Constants
SUPPORT_MONTHS = 18
TARGET_DIR = 'docs-repo'
FILE_PATH = '_snippets/supported-vers-tables/rstudio.md'

CANONICAL_HEADER = "| Supported Version  | Supported Until   |"
CANONICAL_SEPARATOR = "|--------------------|-------------------|"
HEADER_REGEX = r'^\|\s*Supported Version\s*\|\s*Supported Until\s*\|$'
SEPARATOR_REGEX = r'^\|\s*-{10,}\s*\|\s*-{10,}\s*\|$'
LINE_CHECK_REGEX = r'^\|\s*(\d{4}\.\d{2})\s*\|\s*([A-Za-z]+\s+\d{1,2},\s+\d{4})\s*\|$'
EXPECTED_FOOTER = ": {.striped .hover}"

@dataclass  
class TableDate:
    version: str
    expiration: str

    def is_date_expired(self) -> bool:
        try:
            date = datetime.strptime(self.expiration, "%B %d, %Y")
            return date < datetime.now()
        except ValueError:
            return False
        
    def to_line(self) -> str:
        return f"| {self.version:<18} | {self.expiration:<17} |"
    
    def __str__(self) -> str:
        return f"{self.version} (supported until {self.expiration})"

    @classmethod
    def from_line(cls, line: str) -> 'TableDate':
        parts = line.split('|')
        version = parts[1].strip()
        expiration = parts[2].strip()
        return cls(version, expiration)
    
    @classmethod
    def from_version(cls, version: str) -> 'TableDate':
        # Extract YYYY.MM from formats like "2026.01.0+392.pro5" or "2026.01"
        os_version = parse_os_version(version)

        # Calculate end year and month
        total_months = os_version.year * 12 + os_version.month + SUPPORT_MONTHS
        end_year = (total_months - 1) // 12
        end_month = (total_months - 1) % 12 + 1

        # Get last day of the support end month
        last_day = calendar.monthrange(end_year, end_month)[1]
        support_end = datetime(end_year, end_month, last_day)

        return cls(os_version.year_month, support_end.strftime("%B %d, %Y"))


def validate_file(lines: list):
    if len(lines) < 3:
        raise ValueError("File is too short to be valid")

    if not re.match(HEADER_REGEX, lines[0]):
        raise ValueError(
            f"Header mismatch\n   Expected: {CANONICAL_HEADER}\n"
            f"   Found:    {lines[0]}"
        )

    if not re.match(SEPARATOR_REGEX, lines[1]):
        raise ValueError(
            f"Separator mismatch\n   Expected: {CANONICAL_SEPARATOR}\n"
            f"   Found:    {lines[1]}"
        )

    if lines[-1] != EXPECTED_FOOTER:
        raise ValueError(
            f"Footer mismatch\n   Expected: {EXPECTED_FOOTER}\n"
            f"   Found:    {lines[-1]}"
        )

    for i, line in enumerate(lines[2:-1], start=2):
        if not line.strip():
            continue
        if not re.match(LINE_CHECK_REGEX, line):
            raise ValueError(
                f"Line {i + 1} does not match expected format:\n"
                f"   Found: {line}"
            )

    print("File structure validated")


def process_date_lines(lines: list[str], new_version: TableDate) -> list[TableDate]:
    new_lines = []
    for line in lines:
        table_date_line = TableDate.from_line(line)

        if table_date_line.version == new_version.version:
            print(f"Skipping duplicate version: {table_date_line}\n")
            continue

        if table_date_line.is_date_expired():
            print(f"Removing expired version: {table_date_line}\n")
            continue

        new_lines.append(table_date_line)

    print(f"Adding new version: {new_version}\n")

    new_lines = [new_version] + new_lines

    return new_lines


def main():
    parser = argparse.ArgumentParser(
        description='Update RStudio version support table'
    )
    parser.add_argument(
        '--os-version',
        required=True,
        help='RStudio OS (formats: 2026.01.0+392; only YYYY.MM is used)'
    )

    args = parser.parse_args()

    path = Path(TARGET_DIR) / FILE_PATH
    if not path.exists():
        print(f"Error: File not found: {path}")
        return 1

    with open(path, 'r') as f:
        lines = [line.rstrip('\n') for line in f.readlines()]

    validate_file(lines)

    new_version = TableDate.from_version(args.os_version)

    date_lines = [line for line in lines[2:-1] if line.strip()]
    new_data_lines = process_date_lines(date_lines, new_version)

    output_contents = []
    output_contents.append(CANONICAL_HEADER)
    output_contents.append(CANONICAL_SEPARATOR)
    for line in new_data_lines:
        output_contents.append(line.to_line())
    output_contents.append(EXPECTED_FOOTER)

    joined_output = '\n'.join(output_contents)
    with open(path, 'w') as f:
        f.write(joined_output + '\n')

    print(f"Updated file at {FILE_PATH}\n")
    print(joined_output)

    return 0

if __name__ == '__main__':
    sys.exit(main())
