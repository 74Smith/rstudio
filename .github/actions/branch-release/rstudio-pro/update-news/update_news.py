#!/usr/bin/env python3
"""
Merge and rotate NEWS files for rstudio-pro release branch.

This script:
1. Reads NEWS.md (open source) and .github/NEWS.md (workbench)
2. Merges them into version/news/NEWS-{version}-{branch}.md
3. Resets both NEWS.md and .github/NEWS.md to the template
"""

import argparse
import re
from pathlib import Path
from typing import Dict, List, Optional, Tuple

from pydantic import BaseModel, Field

NEWS_TEMPLATE_WORKBENCH = """## Posit Workbench {version} "{codename}" Release Notes

### New
-

### Fixed
-

### Upgrade Instructions

### Dependencies
-"""


class ProductSection(BaseModel):
    """Represents a product section (e.g., RStudio or Posit Workbench) with its items."""
    product_name: str
    items: List[str] = Field(default_factory=list)


class NewsSection(BaseModel):
    """Represents a section (e.g., New, Fixed, etc.) with product subsections."""
    section_name: str
    product_sections: Dict[str, ProductSection] = Field(default_factory=dict)

    def add_item(self, product_name: str, item: str):
        """Add an item to a product subsection."""
        if product_name not in self.product_sections:
            self.product_sections[product_name] = ProductSection(product_name=product_name)
        if item.strip() and item.strip() != "-":
            self.product_sections[product_name].items.append(item)

    def merge_with(self, other: "NewsSection"):
        """Merge another NewsSection into this one."""
        for product_name, product_section in other.product_sections.items():
            if product_name not in self.product_sections:
                self.product_sections[product_name] = ProductSection(product_name=product_name)
            self.product_sections[product_name].items.extend(product_section.items)


class NewsFile(BaseModel):
    """Represents the entire NEWS file structure."""
    version: str = ""
    codename: str = ""
    product: str = ""  # "RStudio" or "Posit Workbench"
    sections: Dict[str, NewsSection] = Field(default_factory=dict)

    def merge_with(self, other: "NewsFile"):
        """Merge another NewsFile into this one."""
        # Merge each section
        for section_name, section in other.sections.items():
            if section_name not in self.sections:
                self.sections[section_name] = NewsSection(section_name=section_name)
            self.sections[section_name].merge_with(section)

    def to_markdown(self) -> str:
        """Convert the NewsFile back to markdown format."""
        lines = []

        # Header
        lines.append(f'## RStudio {self.version} "{self.codename}" Release Notes')
        lines.append("")

        # Define section order (only include sections that exist)
        section_order = [
            "New",
            "Fixed",
            "Deprecated / Removed",
            "Upgrade Instructions",
            "Dependencies"
        ]

        # Define product order within each section
        product_order = ["RStudio", "Posit Workbench"]

        for section_name in section_order:
            section = self.sections.get(section_name)
            if not section:
                continue

            # Check if section has any content
            has_content = any(
                product_section.items
                for product_section in section.product_sections.values()
            )

            if not has_content:
                continue

            lines.append(f"### {section_name}")

            # For Dependencies, output items directly (no product subsections)
            if section_name == "Dependencies":
                # Collect all dependencies from all product sections
                all_deps = []
                for product_section in section.product_sections.values():
                    all_deps.extend(product_section.items)

                # Remove duplicates and sort
                unique_deps = sorted(set(all_deps))

                for item in unique_deps:
                    lines.append(item)
            else:
                # For other sections, output product subsections (only if they have content)
                for product_name in product_order:
                    product_section = section.product_sections.get(product_name)

                    if not product_section or not product_section.items:
                        continue  # Skip empty product subsections

                    lines.append(f"#### {product_name}")

                    for item in product_section.items:
                        lines.append(item)

                    lines.append("")

            lines.append("")

        return "\n".join(lines).rstrip() + "\n"


def parse_news_file(content: str) -> Optional[NewsFile]:
    """
    Parse a NEWS markdown file into a NewsFile object.

    Supports two formats:
    1. With product subsections (legacy merged format)
    2. Without product subsections (simplified format with product in header)
    """
    if not content.strip():
        return None

    lines = content.split("\n")
    news_file = NewsFile()

    # Parse header - try both RStudio and Posit Workbench patterns
    header_line = lines[0] if lines else ""

    # Try RStudio format
    header_match = re.match(r'## RStudio (\d+\.\d+\.\d+) "([^"]+)" Release Notes', header_line)
    if header_match:
        news_file.version = header_match.group(1)
        news_file.codename = header_match.group(2)
        news_file.product = "RStudio"
    else:
        # Try Posit Workbench format
        header_match = re.match(r'## Posit Workbench (\d+\.\d+\.\d+) "([^"]+)" Release Notes', header_line)
        if header_match:
            news_file.version = header_match.group(1)
            news_file.codename = header_match.group(2)
            news_file.product = "Posit Workbench"

    current_section = None
    current_product = None

    for line in lines[1:]:
        # Section header (### New, ### Fixed, etc.)
        if line.startswith("### "):
            section_name = line[4:].strip()
            current_section = NewsSection(section_name=section_name)
            news_file.sections[section_name] = current_section
            # If file has product in header, use that as current product
            current_product = news_file.product if news_file.product else None

        # Product subsection (#### RStudio, #### Posit Workbench)
        elif line.startswith("#### "):
            product_name = line[5:].strip()
            current_product = product_name
            if current_section:
                if product_name not in current_section.product_sections:
                    current_section.product_sections[product_name] = ProductSection(product_name=product_name)

        # Item line (starts with -, or is a dependency line)
        elif line.strip() and current_section:
            # Skip placeholder "-" lines
            if line.strip() == "-":
                continue

            # For Dependencies section, add lines directly without product
            if current_section.section_name == "Dependencies":
                # Use product from header if available, otherwise "Dependencies"
                dep_product = news_file.product if news_file.product else "Dependencies"
                if dep_product not in current_section.product_sections:
                    current_section.product_sections[dep_product] = ProductSection(product_name=dep_product)
                current_section.product_sections[dep_product].items.append(line)
            # For other sections, add to current product if we have one
            elif current_product:
                current_section.add_item(current_product, line)

    return news_file


def get_codename_from_news(news_content: str) -> str:
    """Extract the codename from the NEWS file header."""
    # Try RStudio format
    match = re.search(r'## (?:RStudio|Posit Workbench) \d+\.\d+\.\d+ "([^"]+)" Release Notes', news_content)
    if match:
        return match.group(1)
    return ""


def merge_news_files(news_md_path: Path, github_news_path: Path) -> str:
    """
    Merge NEWS.md and .github/NEWS.md files by collating sections and products.

    The merged file combines both files, with each section containing items from
    both RStudio and Posit Workbench products.
    """
    news_content = news_md_path.read_text() if news_md_path.exists() else ""
    github_news_content = github_news_path.read_text() if github_news_path.exists() else ""

    # If .github/NEWS.md is empty or just whitespace, use NEWS.md as-is
    if not github_news_content.strip():
        return news_content

    # If NEWS.md is empty or just whitespace, use .github/NEWS.md as-is
    if not news_content.strip():
        return github_news_content

    # Parse both files
    news_file = parse_news_file(news_content)
    github_news_file = parse_news_file(github_news_content)

    if not news_file:
        return github_news_content
    if not github_news_file:
        return news_content

    # Merge the files
    news_file.merge_with(github_news_file)

    # Convert back to markdown
    return news_file.to_markdown()


def create_merged_news_file(
    version: str,
    branch_name: str,
    repo_root: Path
) -> Tuple[bool, str]:
    """
    Create the merged NEWS file in version/news/.

    Returns:
        Tuple of (success, message)
    """
    news_md_path = repo_root / "NEWS.md"
    github_news_path = repo_root / ".github" / "NEWS.md"

    # Read and merge the NEWS files
    merged_content = merge_news_files(news_md_path, github_news_path)

    if not merged_content.strip():
        return False, "Both NEWS files are empty"

    # Extract codename from the merged content
    codename = get_codename_from_news(merged_content)
    if not codename:
        return False, "Could not extract codename from NEWS files"

    # Create the output file path
    news_dir = repo_root / "version" / "news"
    news_dir.mkdir(parents=True, exist_ok=True)

    output_filename = f"NEWS-{version}-{branch_name}.md"
    output_path = news_dir / output_filename

    # Write the merged content
    output_path.write_text(merged_content)

    return True, f"Created {output_path}"


def reset_news_files(
    version: str,
    repo_root: Path
) -> Tuple[bool, str]:
    """
    Reset .github/NEWS.md to Posit Workbench template.

    Note: NEWS.md (RStudio) is not reset here as it's handled in the open source repo.

    Returns:
        Tuple of (success, message)
    """
    news_md_path = repo_root / "NEWS.md"
    github_news_path = repo_root / ".github" / "NEWS.md"

    # Extract codename from current NEWS.md
    current_content = news_md_path.read_text() if news_md_path.exists() else ""
    codename = get_codename_from_news(current_content)

    if not codename:
        # Try .github/NEWS.md if NEWS.md doesn't have it
        github_content = github_news_path.read_text() if github_news_path.exists() else ""
        codename = get_codename_from_news(github_content)

    if not codename:
        return False, "Could not extract codename from NEWS files"

    # Generate template content for Posit Workbench
    workbench_template = NEWS_TEMPLATE_WORKBENCH.format(version=version, codename=codename)

    # Write template only to .github/NEWS.md
    github_news_path.write_text(workbench_template + "\n")

    return True, f"Reset .github/NEWS.md (Posit Workbench) to template for version {version}"


def validate_version_format(version: str) -> bool:
    """
    Validate that the version matches the expected format: YYYY.MM.P

    Examples: 2026.04.0, 2025.12.1
    """
    pattern = r'^\d{4}\.\d{2}\.\d+$'
    return re.match(pattern, version) is not None


def main():
    parser = argparse.ArgumentParser(
        description="Merge and rotate NEWS files for rstudio-pro release"
    )
    parser.add_argument(
        "--release-version",
        required=True,
        help="Release version (e.g., 2026.04.0)"
    )
    parser.add_argument(
        "--branch-name",
        required=True,
        help="Release branch name (lowercase with hyphens, e.g., globemaster-allium)"
    )
    parser.add_argument(
        "--repo-root",
        type=Path,
        default=None,
        help="Root directory of the repository (default: detect from script location)"
    )

    args = parser.parse_args()

    # Validate version format
    if not validate_version_format(args.release_version):
        print(f"Error: Invalid version format '{args.release_version}'")
        print("Expected format: YYYY.MM.P (e.g., 2026.04.0)")
        return 1

    # Determine repo root
    if args.repo_root:
        repo_root = args.repo_root
    else:
        # Script is in .github/actions/branch-release/rstudio-pro/update-news/
        # So repo root is 5 levels up
        repo_root = Path(__file__).resolve().parent.parent.parent.parent.parent.parent

    print(f"Repository root: {repo_root}")
    print(f"Release version: {args.release_version}")
    print(f"Branch name: {args.branch_name}")

    # Step 1: Create merged NEWS file
    print("\n1. Creating merged NEWS file...")
    success, message = create_merged_news_file(args.release_version, args.branch_name, repo_root)
    if not success:
        print(f"Error: {message}")
        return 1
    print(f"Success: {message}")

    # Step 2: Reset NEWS files to template
    print("\n2. Resetting NEWS files to template...")
    success, message = reset_news_files(args.release_version, repo_root)
    if not success:
        print(f"Error: {message}")
        return 1
    print(f"Success: {message}")

    print("\n✓ NEWS file rotation complete!")
    return 0


if __name__ == "__main__":
    exit(main())
