#!/usr/bin/env python3
"""
Extract target repository information from PR URL.

This script parses a GitHub PR URL and extracts the repository name
for GitHub App token generation.
"""
import argparse
import sys


def parse_pr_url(pr_url: str) -> tuple[str, str]:
    """
    Parse a GitHub PR URL to extract repository information.

    Args:
        pr_url: Full PR URL (e.g., https://github.com/owner/repo/pull/123)

    Returns:
        Tuple of (repository, repo_name) where:
        - repository: Full repository in "owner/repo" format
        - repo_name: Repository name without owner

    Raises:
        ValueError: If URL format is invalid
    """
    if not pr_url.startswith("https://github.com/"):
        raise ValueError(f"Invalid PR URL: must start with https://github.com/")

    parts = pr_url.replace("https://github.com/", "").split("/")
    if len(parts) < 4 or parts[2] != "pull":
        raise ValueError(
            f"Invalid PR URL format. Expected: https://github.com/owner/repo/pull/123"
        )

    repository = f"{parts[0]}/{parts[1]}"
    repo_name = parts[1]

    return repository, repo_name


def main():
    parser = argparse.ArgumentParser(
        description="Extract target repository information from PR URL"
    )
    parser.add_argument(
        "--pr-url",
        required=True,
        help="Full PR URL (e.g., https://github.com/owner/repo/pull/123)"
    )
    parser.add_argument(
        "--output-file",
        required=True,
        help="File to write outputs (GitHub Actions format)"
    )

    args = parser.parse_args()

    try:
        repository, repo_name = parse_pr_url(args.pr_url)
    except ValueError as e:
        print(f"Error: {e}", file=sys.stderr)
        sys.exit(1)

    # Write outputs for GitHub Actions
    with open(args.output_file, "a") as f:
        f.write(f"repository={repository}\n")
        f.write(f"repo-name={repo_name}\n")

    print(f"Repository: {repository}")
    print(f"Repo name: {repo_name}")


if __name__ == "__main__":
    main()
