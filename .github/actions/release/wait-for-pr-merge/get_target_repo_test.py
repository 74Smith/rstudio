#!/usr/bin/env python3
"""Tests for get_target_repo.py"""
import pytest
from get_target_repo import parse_pr_url


def test_parse_pr_url_valid():
    """Test parsing a valid PR URL."""
    repository, repo_name = parse_pr_url("https://github.com/rstudio/rstudio-pro/pull/123")
    assert repository == "rstudio/rstudio-pro"
    assert repo_name == "rstudio-pro"


def test_parse_pr_url_different_repo():
    """Test parsing a PR URL for a different repository."""
    repository, repo_name = parse_pr_url("https://github.com/owner/repo/pull/456")
    assert repository == "owner/repo"
    assert repo_name == "repo"


def test_parse_pr_url_invalid_no_github():
    """Test that non-GitHub URLs are rejected."""
    with pytest.raises(ValueError, match="must start with https://github.com/"):
        parse_pr_url("https://example.com/owner/repo/pull/123")


def test_parse_pr_url_invalid_format():
    """Test that invalid URL formats are rejected."""
    with pytest.raises(ValueError, match="Invalid PR URL format"):
        parse_pr_url("https://github.com/owner/repo/123")


def test_parse_pr_url_invalid_not_pull():
    """Test that non-PR URLs are rejected."""
    with pytest.raises(ValueError, match="Invalid PR URL format"):
        parse_pr_url("https://github.com/owner/repo/issues/123")


def test_parse_pr_url_missing_parts():
    """Test that incomplete URLs are rejected."""
    with pytest.raises(ValueError, match="Invalid PR URL format"):
        parse_pr_url("https://github.com/owner/pull/123")
