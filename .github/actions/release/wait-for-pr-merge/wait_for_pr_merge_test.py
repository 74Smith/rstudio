#!/usr/bin/env python3
"""
Tests for wait_for_pr_merge.py
"""
import json
import pytest
from unittest.mock import Mock, patch
from wait_for_pr_merge import (
    parse_pr_url,
    get_pr_state,
    wait_for_pr_merge,
    format_elapsed_time,
    generate_jwt,
    get_installation_id,
    generate_installation_token,
    refresh_github_token,
    PRState,
    TOKEN_REFRESH_SECONDS
)


class TestParsePRUrl:
    """Tests for parse_pr_url function."""

    def test_valid_pr_url(self):
        """Test parsing a valid PR URL."""
        url = "https://github.com/rstudio/rstudio-pro/pull/123"
        repo, pr_num = parse_pr_url(url)
        assert repo == "rstudio/rstudio-pro"
        assert pr_num == "123"

    def test_valid_pr_url_different_org(self):
        """Test parsing a PR URL from different organization."""
        url = "https://github.com/anthropics/claude/pull/456"
        repo, pr_num = parse_pr_url(url)
        assert repo == "anthropics/claude"
        assert pr_num == "456"

    def test_invalid_url_not_github(self):
        """Test that non-GitHub URLs are rejected."""
        url = "https://gitlab.com/owner/repo/pull/123"
        with pytest.raises(ValueError, match="must start with https://github.com/"):
            parse_pr_url(url)

    def test_invalid_url_wrong_format(self):
        """Test that incorrectly formatted URLs are rejected."""
        url = "https://github.com/owner/repo/issues/123"
        with pytest.raises(ValueError, match="Invalid PR URL format"):
            parse_pr_url(url)

    def test_invalid_url_missing_parts(self):
        """Test that URLs with missing parts are rejected."""
        url = "https://github.com/owner/pull/123"
        with pytest.raises(ValueError, match="Invalid PR URL format"):
            parse_pr_url(url)

    def test_invalid_pr_number(self):
        """Test that non-numeric PR numbers are rejected."""
        url = "https://github.com/owner/repo/pull/abc"
        with pytest.raises(ValueError, match="Invalid PR number"):
            parse_pr_url(url)


class TestGetPRState:
    """Tests for get_pr_state function."""

    @patch('subprocess.run')
    def test_merged_pr(self, mock_run):
        """Test getting state of a merged PR."""
        mock_run.return_value = Mock(
            stdout=json.dumps({
                "state": "MERGED",
                "closed": True,
                "mergedAt": "2024-01-15T10:30:00Z",
                "title": "Fix bug in authentication",
                "url": "https://github.com/owner/repo/pull/123"
            })
        )

        state = get_pr_state("owner/repo", "123")

        assert state.state == "MERGED"
        assert state.is_merged is True
        assert state.merged_at == "2024-01-15T10:30:00Z"
        assert state.title == "Fix bug in authentication"
        assert state.url == "https://github.com/owner/repo/pull/123"

        mock_run.assert_called_once_with(
            ["gh", "pr", "view", "123", "--repo", "owner/repo",
             "--json", "state,closed,mergedAt,title,url"],
            capture_output=True,
            text=True,
            check=True
        )

    @patch('subprocess.run')
    def test_open_pr(self, mock_run):
        """Test getting state of an open PR."""
        mock_run.return_value = Mock(
            stdout=json.dumps({
                "state": "OPEN",
                "closed": False,
                "mergedAt": None,
                "title": "Add new feature",
                "url": "https://github.com/owner/repo/pull/456"
            })
        )

        state = get_pr_state("owner/repo", "456")

        assert state.state == "OPEN"
        assert state.is_merged is False
        assert state.merged_at is None
        assert state.title == "Add new feature"

    @patch('subprocess.run')
    def test_closed_unmerged_pr(self, mock_run):
        """Test getting state of a closed but unmerged PR."""
        mock_run.return_value = Mock(
            stdout=json.dumps({
                "state": "CLOSED",
                "closed": True,
                "mergedAt": None,
                "title": "Abandoned PR",
                "url": "https://github.com/owner/repo/pull/789"
            })
        )

        state = get_pr_state("owner/repo", "789")

        assert state.state == "CLOSED"
        assert state.is_merged is False
        assert state.merged_at is None


class TestFormatElapsedTime:
    """Tests for format_elapsed_time function."""

    def test_zero_seconds(self):
        """Test formatting zero seconds."""
        assert format_elapsed_time(0) == "0h 0m"

    def test_only_minutes(self):
        """Test formatting time with only minutes."""
        assert format_elapsed_time(300) == "0h 5m"  # 5 minutes

    def test_only_hours(self):
        """Test formatting time with only hours."""
        assert format_elapsed_time(7200) == "2h 0m"  # 2 hours

    def test_hours_and_minutes(self):
        """Test formatting time with both hours and minutes."""
        assert format_elapsed_time(9000) == "2h 30m"  # 2.5 hours


class TestWaitForPRMerge:
    """Tests for wait_for_pr_merge function."""

    @patch('wait_for_pr_merge.get_pr_state')
    @patch('time.sleep')
    def test_immediate_merge(self, mock_sleep, mock_get_pr_state):
        """Test when PR is already merged."""
        mock_get_pr_state.return_value = PRState(
            state="MERGED",
            is_merged=True,
            merged_at="2024-01-15T10:30:00Z",
            title="Test PR",
            url="https://github.com/owner/repo/pull/123"
        )

        merged, state, elapsed = wait_for_pr_merge("owner/repo", "123", 1.0, 0.1)

        assert merged is True
        assert state == "merged"
        assert elapsed >= 0
        mock_sleep.assert_not_called()

    @patch('wait_for_pr_merge.get_pr_state')
    @patch('time.sleep')
    @patch('time.time')
    def test_merge_after_wait(self, mock_time, mock_sleep, mock_get_pr_state):
        """Test when PR is merged after waiting."""
        # Simulate time passing
        mock_time.side_effect = [0, 300, 600]  # Start, after 5 min, after 10 min

        # First check: open, second check: merged
        mock_get_pr_state.side_effect = [
            PRState(
                state="OPEN",
                is_merged=False,
                merged_at=None,
                title="Test PR",
                url="https://github.com/owner/repo/pull/123"
            ),
            PRState(
                state="MERGED",
                is_merged=True,
                merged_at="2024-01-15T10:30:00Z",
                title="Test PR",
                url="https://github.com/owner/repo/pull/123"
            )
        ]

        merged, state, elapsed = wait_for_pr_merge("owner/repo", "123", 1.0, 0.1)

        assert merged is True
        assert state == "merged"
        assert elapsed >= 0
        mock_sleep.assert_called()

    @patch('wait_for_pr_merge.get_pr_state')
    @patch('time.sleep')
    def test_closed_without_merge(self, mock_sleep, mock_get_pr_state):
        """Test when PR is closed without merging."""
        mock_get_pr_state.return_value = PRState(
            state="CLOSED",
            is_merged=False,
            merged_at=None,
            title="Test PR",
            url="https://github.com/owner/repo/pull/123"
        )

        merged, state, elapsed = wait_for_pr_merge("owner/repo", "123", 1.0, 0.1)

        assert merged is False
        assert state == "closed"
        assert elapsed >= 0
        mock_sleep.assert_not_called()

    @patch('wait_for_pr_merge.get_pr_state')
    @patch('time.sleep')
    @patch('time.time')
    def test_timeout(self, mock_time, _, mock_get_pr_state):
        """Test when waiting times out."""
        # Simulate timeout: start at 0, then exceed 1 hour (3600 seconds)
        mock_time.side_effect = [0, 3700]

        mock_get_pr_state.return_value = PRState(
            state="OPEN",
            is_merged=False,
            merged_at=None,
            title="Test PR",
            url="https://github.com/owner/repo/pull/123"
        )

        merged, state, elapsed = wait_for_pr_merge("owner/repo", "123", 1.0, 0.1)

        assert merged is False
        assert state == "open"
        assert elapsed > 0


class TestDryRunMode:
    """Tests for dry-run mode functionality."""

    @patch('sys.argv', ['wait_for_pr_merge.py', '--pr-url', 'https://github.com/rstudio/rstudio-pro/pull/1', '--dry-run'])
    @patch('wait_for_pr_merge.get_pr_state')
    @patch('time.sleep')
    def test_dry_run_with_pr_url(self, _, mock_get_pr_state):
        """Test that dry-run mode works with PR URL."""
        from wait_for_pr_merge import main

        mock_get_pr_state.return_value = PRState(
            state="MERGED",
            is_merged=True,
            merged_at="2024-01-15T10:30:00Z",
            title="Test PR",
            url="https://github.com/rstudio/rstudio-pro/pull/1"
        )

        main()

        # Verify it checked PR #1
        mock_get_pr_state.assert_called_with("rstudio/rstudio-pro", "1")


class TestTokenRefresh:
    """Tests for token refresh functionality."""

    @patch('jwt.encode')
    def test_generate_jwt(self, mock_encode):
        """Test JWT generation."""
        mock_encode.return_value = "test.jwt.token"

        result = generate_jwt("123456", "-----BEGIN RSA PRIVATE KEY-----\ntest\n-----END RSA PRIVATE KEY-----")

        assert result == "test.jwt.token"
        mock_encode.assert_called_once()

    @patch('requests.get')
    def test_get_installation_id_success(self, mock_get):
        """Test getting installation ID successfully."""
        mock_response = Mock()
        mock_response.status_code = 200
        mock_response.json.return_value = {"id": 12345678}
        mock_get.return_value = mock_response

        result = get_installation_id("jwt.token", "owner/repo")

        assert result == "12345678"
        mock_get.assert_called_once()

    @patch('requests.get')
    def test_get_installation_id_failure(self, mock_get):
        """Test handling installation ID lookup failure."""
        mock_response = Mock()
        mock_response.status_code = 404
        mock_response.text = "Not found"
        mock_get.return_value = mock_response

        with pytest.raises(RuntimeError, match="Failed to get installation ID"):
            get_installation_id("jwt.token", "owner/repo")

    @patch('requests.post')
    def test_generate_installation_token_success(self, mock_post):
        """Test generating installation token successfully."""
        mock_response = Mock()
        mock_response.status_code = 201
        mock_response.json.return_value = {"token": "ghs_newtoken123"}
        mock_post.return_value = mock_response

        result = generate_installation_token("jwt.token", "12345678")

        assert result == "ghs_newtoken123"
        mock_post.assert_called_once()

    @patch('requests.post')
    def test_generate_installation_token_failure(self, mock_post):
        """Test handling installation token generation failure."""
        mock_response = Mock()
        mock_response.status_code = 403
        mock_response.text = "Forbidden"
        mock_post.return_value = mock_response

        with pytest.raises(RuntimeError, match="Failed to generate token"):
            generate_installation_token("jwt.token", "12345678")

    @patch('wait_for_pr_merge.generate_jwt')
    @patch('wait_for_pr_merge.get_installation_id')
    @patch('wait_for_pr_merge.generate_installation_token')
    def test_refresh_github_token(self, mock_gen_token, mock_get_id, mock_gen_jwt):
        """Test full token refresh flow."""
        mock_gen_jwt.return_value = "jwt.token"
        mock_get_id.return_value = "12345678"
        mock_gen_token.return_value = "ghs_newtoken123"

        result = refresh_github_token("123456", "private_key", "owner/repo")

        assert result == "ghs_newtoken123"
        mock_gen_jwt.assert_called_once_with("123456", "private_key")
        mock_get_id.assert_called_once_with("jwt.token", "owner/repo")
        mock_gen_token.assert_called_once_with("jwt.token", "12345678")

    @patch('wait_for_pr_merge.get_pr_state')
    @patch('wait_for_pr_merge.refresh_github_token')
    @patch('time.sleep')
    @patch('time.time')
    def test_token_refresh_during_wait(self, mock_time, mock_sleep, mock_refresh, mock_get_pr_state):
        """Test that token is refreshed during long wait."""
        # Simulate time: start, just before refresh threshold, after refresh
        mock_time.side_effect = [
            0,                           # start
            TOKEN_REFRESH_SECONDS - 1,   # just before refresh (first check)
            TOKEN_REFRESH_SECONDS + 1,   # after refresh threshold (trigger refresh)
            TOKEN_REFRESH_SECONDS + 1,   # time check after refresh
        ]

        # First check: open (before refresh), second check: merged (after refresh)
        mock_get_pr_state.side_effect = [
            PRState(
                state="OPEN",
                is_merged=False,
                merged_at=None,
                title="Test PR",
                url="https://github.com/owner/repo/pull/123"
            ),
            PRState(
                state="MERGED",
                is_merged=True,
                merged_at="2024-01-15T10:30:00Z",
                title="Test PR",
                url="https://github.com/owner/repo/pull/123"
            )
        ]

        mock_refresh.return_value = "ghs_refreshed_token"

        merged, state, _ = wait_for_pr_merge(
            "owner/repo", "123", 2.0, 0.1,
            app_id="123456",
            private_key="private_key" #pragma: allowlist secret
        )

        assert merged is True
        assert state == "merged"
        mock_refresh.assert_called_once_with("123456", "private_key", "owner/repo")

    @patch('wait_for_pr_merge.get_pr_state')
    @patch('wait_for_pr_merge.refresh_github_token')
    @patch('time.sleep')
    def test_no_token_refresh_without_credentials(self, _, mock_refresh, mock_get_pr_state):
        """Test that token refresh is not attempted without credentials."""
        mock_get_pr_state.return_value = PRState(
            state="MERGED",
            is_merged=True,
            merged_at="2024-01-15T10:30:00Z",
            title="Test PR",
            url="https://github.com/owner/repo/pull/123"
        )

        merged, state, _ = wait_for_pr_merge(
            "owner/repo", "123", 1.0, 0.1
            # No app_id or private_key provided
        )

        assert merged is True
        assert state == "merged"
        mock_refresh.assert_not_called()


if __name__ == "__main__":
    pytest.main([__file__, "-v"])
