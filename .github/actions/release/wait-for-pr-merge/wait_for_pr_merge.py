#!/usr/bin/env python3
"""
Wait for a GitHub PR to be merged.

Monitors a PR's state and waits until it is merged or times out.
"""
import argparse
import json
import os
import subprocess
import sys
import time
from dataclasses import dataclass
from datetime import datetime, timedelta, timezone
from typing import Optional

import jwt
import requests


@dataclass
class PRState:
    """Represents the current state of a PR."""
    state: str  # OPEN, CLOSED, MERGED
    is_merged: bool
    merged_at: Optional[str]
    title: str
    url: str


# Token lifetime constants
TOKEN_LIFETIME_SECONDS = 3600  # GitHub App tokens expire after 1 hour
TOKEN_REFRESH_SECONDS = 3000   # Refresh after 50 minutes (10 min buffer)


def generate_jwt(app_id: str, private_key: str) -> str:
    """
    Generate a JWT for GitHub App authentication.

    Args:
        app_id: GitHub App ID
        private_key: GitHub App private key (PEM format)

    Returns:
        JWT token string
    """
    # JWT expires in 10 minutes (GitHub's maximum)
    now = datetime.now(timezone.utc)
    payload = {
        "iat": int(now.timestamp()),
        "exp": int((now + timedelta(minutes=10)).timestamp()),
        "iss": app_id
    }

    return jwt.encode(payload, private_key, algorithm="RS256")


def get_installation_id(jwt_token: str, repository: str) -> str:
    """
    Get the installation ID for a repository.

    Args:
        jwt_token: GitHub App JWT token
        repository: Repository in format "owner/repo"

    Returns:
        Installation ID as string

    Raises:
        RuntimeError: If unable to get installation ID
    """
    owner, repo = repository.split("/")
    url = f"https://api.github.com/repos/{owner}/{repo}/installation"

    headers = {
        "Authorization": f"Bearer {jwt_token}",
        "Accept": "application/vnd.github+json",
        "X-GitHub-Api-Version": "2022-11-28"
    }

    response = requests.get(url, headers=headers)

    if response.status_code != 200:
        raise RuntimeError(
            f"Failed to get installation ID: {response.status_code} {response.text}"
        )

    return str(response.json()["id"])


def generate_installation_token(jwt_token: str, installation_id: str) -> str:
    """
    Generate an installation access token.

    Args:
        jwt_token: GitHub App JWT token
        installation_id: Installation ID

    Returns:
        Installation access token

    Raises:
        RuntimeError: If unable to generate token
    """
    url = f"https://api.github.com/app/installations/{installation_id}/access_tokens"

    headers = {
        "Authorization": f"Bearer {jwt_token}",
        "Accept": "application/vnd.github+json",
        "X-GitHub-Api-Version": "2022-11-28"
    }

    response = requests.post(url, headers=headers)

    if response.status_code != 201:
        raise RuntimeError(
            f"Failed to generate token: {response.status_code} {response.text}"
        )

    return response.json()["token"]


def refresh_github_token(app_id: str, private_key: str, repository: str) -> str:
    """
    Generate a new GitHub App installation token.

    Args:
        app_id: GitHub App ID
        private_key: GitHub App private key (PEM format)
        repository: Repository in format "owner/repo"

    Returns:
        New installation access token

    Raises:
        RuntimeError: If unable to generate token
    """
    jwt_token = generate_jwt(app_id, private_key)
    installation_id = get_installation_id(jwt_token, repository)
    return generate_installation_token(jwt_token, installation_id)


def parse_pr_url(pr_url: str) -> tuple[str, str]:
    """
    Parse a GitHub PR URL into repository and PR number.

    Args:
        pr_url: Full PR URL (e.g., https://github.com/owner/repo/pull/123)

    Returns:
        Tuple of (repository, pr_number) where repository is "owner/repo"

    Raises:
        ValueError: If URL format is invalid
    """
    # Expected format: https://github.com/owner/repo/pull/123
    if not pr_url.startswith("https://github.com/"):
        raise ValueError(f"Invalid PR URL: must start with https://github.com/")

    parts = pr_url.replace("https://github.com/", "").split("/")
    if len(parts) != 4 or parts[2] != "pull":
        raise ValueError(
            f"Invalid PR URL format. Expected: https://github.com/owner/repo/pull/123"
        )

    repository = f"{parts[0]}/{parts[1]}"
    pr_number = parts[3]

    if not pr_number.isdigit():
        raise ValueError(f"Invalid PR number: {pr_number}")

    return repository, pr_number


def get_pr_state(repository: str, pr_number: str) -> PRState:
    """
    Get the current state of a PR using gh CLI.

    Args:
        repository: Repository in format "owner/repo"
        pr_number: PR number as string

    Returns:
        PRState object with current PR information

    Raises:
        subprocess.CalledProcessError: If gh command fails
    """
    result = subprocess.run(
        [
            "gh", "pr", "view", pr_number,
            "--repo", repository,
            "--json", "state,closed,mergedAt,title,url"
        ],
        capture_output=True,
        text=True,
        check=True
    )

    data = json.loads(result.stdout)

    # Determine if merged based on mergedAt field
    merged_at = data.get("mergedAt")
    is_merged = merged_at is not None and merged_at != ""

    return PRState(
        state=data["state"],
        is_merged=is_merged,
        merged_at=merged_at,
        title=data["title"],
        url=data["url"]
    )


def format_elapsed_time(seconds: int) -> str:
    """Format elapsed time in human-readable format."""
    hours = seconds // 3600
    minutes = (seconds % 3600) // 60
    return f"{hours}h {minutes}m"


def wait_for_pr_merge(
    repository: str,
    pr_number: str,
    timeout_hours: float,
    poll_interval_minutes: float,
    app_id: Optional[str] = None,
    private_key: Optional[str] = None
) -> tuple[bool, str, int]:
    """
    Wait for a PR to be merged.

    Args:
        repository: Repository in format "owner/repo"
        pr_number: PR number as string
        timeout_hours: Maximum time to wait in hours
        poll_interval_minutes: Time between checks in minutes
        app_id: GitHub App ID for token refresh (optional)
        private_key: GitHub App private key for token refresh (optional)

    Returns:
        Tuple of (merged, final_state, elapsed_minutes) where:
        - merged: True if PR was merged
        - final_state: "merged", "closed", or "open"
        - elapsed_minutes: Total time waited in minutes
    """
    print(f"Monitoring PR #{pr_number} in {repository}")
    print(f"Timeout: {timeout_hours} hours")
    print(f"Poll interval: {poll_interval_minutes} minutes")

    if app_id and private_key:
        print(f"Token refresh: Enabled (will refresh every 50 minutes)")
    else:
        print(f"Token refresh: Disabled (using existing token)")

    print()

    start_time = time.time()
    timeout_seconds = timeout_hours * 3600
    poll_interval_seconds = poll_interval_minutes * 60
    last_token_refresh = start_time

    while True:
        # Refresh token if needed (every 50 minutes)
        current_time = time.time()
        if app_id and private_key:
            time_since_refresh = current_time - last_token_refresh
            if time_since_refresh >= TOKEN_REFRESH_SECONDS:
                print(f"Refreshing GitHub token (last refresh: {int(time_since_refresh / 60)} minutes ago)...")
                try:
                    new_token = refresh_github_token(app_id, private_key, repository)
                    os.environ['GH_TOKEN'] = new_token
                    last_token_refresh = current_time
                    print("✓ Token refreshed successfully")
                    print()
                except RuntimeError as e:
                    print(f"✗ Failed to refresh token: {e}")
                    print("Continuing with existing token...")
                    print()
        try:
            pr_state = get_pr_state(repository, pr_number)
        except subprocess.CalledProcessError as e:
            print(f"Error checking PR state: {e.stderr}")
            sys.exit(1)

        elapsed_seconds = int(current_time - start_time)
        elapsed_minutes = elapsed_seconds // 60

        timestamp = datetime.now().strftime("%Y-%m-%d %H:%M:%S")
        print(f"[{timestamp}] Elapsed: {format_elapsed_time(elapsed_seconds)}")
        print(f"  PR: {pr_state.title}")
        print(f"  URL: {pr_state.url}")
        print(f"  State: {pr_state.state}")

        # Check if PR is merged
        if pr_state.is_merged:
            print()
            print(f"✓ PR #{pr_number} was merged!")
            print(f"  Merged at: {pr_state.merged_at}")
            print(f"  Total wait time: {format_elapsed_time(elapsed_seconds)}")
            return True, "merged", elapsed_minutes

        # Check if PR is closed (but not merged)
        if pr_state.state == "CLOSED":
            print()
            print(f"✗ PR #{pr_number} was closed without merging")
            print(f"  Total wait time: {format_elapsed_time(elapsed_seconds)}")
            return False, "closed", elapsed_minutes

        # Check for timeout
        if elapsed_seconds >= timeout_seconds:
            print()
            print(f"✗ Timeout reached after {timeout_hours} hours")
            print(f"  PR #{pr_number} is still open")
            return False, "open", elapsed_minutes

        # Calculate remaining time
        remaining_seconds = int(timeout_seconds - elapsed_seconds)
        print(f"  Time remaining: {format_elapsed_time(remaining_seconds)}")
        print(f"  Next check in {poll_interval_minutes} minutes...")
        print()

        time.sleep(poll_interval_seconds)


def main():
    parser = argparse.ArgumentParser(
        description="Wait for a GitHub PR to be merged"
    )

    parser.add_argument(
        "--pr-url",
        required=True,
        help="Full PR URL (e.g., https://github.com/owner/repo/pull/123)"
    )
    parser.add_argument(
        "--timeout-hours",
        type=float,
        default=8.0,
        help="Maximum time to wait in hours (default: 8)"
    )
    parser.add_argument(
        "--poll-interval-minutes",
        type=float,
        default=5.0,
        help="Time between checks in minutes (default: 5)"
    )
    parser.add_argument(
        "--output-file",
        help="File to write outputs (GitHub Actions format)"
    )
    parser.add_argument(
        "--dry-run",
        action="store_true",
        help="Run in dry-run mode (for testing)"
    )

    args = parser.parse_args()

    # Parse PR URL to get repository and PR number
    try:
        repository, pr_number = parse_pr_url(args.pr_url)
    except ValueError as e:
        print(f"Error: {e}", file=sys.stderr)
        sys.exit(1)

    # Get GitHub App credentials from environment variables
    app_id = os.environ.get('GITHUB_APP_ID')
    private_key = os.environ.get('GITHUB_APP_PRIVATE_KEY')

    # Wait for merge
    merged, final_state, elapsed_minutes = wait_for_pr_merge(
        repository,
        pr_number,
        args.timeout_hours,
        args.poll_interval_minutes,
        app_id,
        private_key
    )

    # Write outputs for GitHub Actions
    if args.output_file:
        with open(args.output_file, "a") as f:
            f.write(f"merged={str(merged).lower()}\n")
            f.write(f"timed-out={str(final_state == 'open').lower()}\n")
            f.write(f"pr-state={final_state}\n")
            f.write(f"elapsed-minutes={elapsed_minutes}\n")

    # Exit with error if not merged
    if not merged:
        sys.exit(1)


if __name__ == "__main__":
    main()
