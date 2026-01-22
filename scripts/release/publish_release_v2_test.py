#!/usr/bin/env python3
import pytest
import tempfile
import yaml

from unittest.mock import MagicMock, patch

from publish_release_v2 import (
    # CONSTANTS
    RSTUDIO_RELEASE_NOTES_PATH,    DOCS_VARS_PATH,    DASH_COM_BUILDS_PATH,    # FUNCTIONS - Branch names
    get_rstudio_dash_com_branch_name,
    get_rstudio_branch_name,
    get_rstudio_pro_admin_guide_branch_name,
    get_docs_branch_name,
    get_rstudio_aws_main_branch_name,
    get_rstudio_latest_builds_branch_name,
    # FUNCTIONS - rstudio-com
    rstudio_dash_com_clone,
    rstudio_dash_com_checkout,    rstudio_dash_com_update_builds,    rstudio_dash_com_open_pr,    # FUNCTIONS - rstudio release notes
    rstudio_checkout_hash,    rstudio_update_release_notes,    # FUNCTIONS - rstudio-pro admin guide
    rstudio_pro_update_admin_guide_slurm_integration,    # FUNCTIONS - docs.rstudio.com
    rstudio_docs_update_vars,    # FUNCTIONS - aws-main
    rstudio_aws_main_update_redirects,    # FUNCTIONS - latest-builds
    rstudio_latest_builds_create_release_file,    # FUNCTIONS - tagging
    rstudio_check_tag_commit,    rstudio_tag,    rstudio_push_tag,    # FUNCTIONS - escrow
    escrow_source_code,    # CLASSES
    PRTracker,
    # UTILITIES
    print_pr_summary,
)

from release_common import LocalRepo
from test_helpers import mock_output_writer


# **********************************
# PR TRACKER TESTS
# **********************************


def test_pr_tracker_initialization():
    tracker = PRTracker()
    assert tracker.prs == []


def test_pr_tracker_add_pr():
    tracker = PRTracker()
    tracker.add_pr("test/repo", "test-branch", "https://github.com/test/repo/pull/1", "Test description")

    prs = tracker.get_all_prs()
    assert len(prs) == 1
    assert prs[0]["repo"] == "test/repo"
    assert prs[0]["branch"] == "test-branch"
    assert prs[0]["url"] == "https://github.com/test/repo/pull/1"
    assert prs[0]["description"] == "Test description"


def test_pr_tracker_multiple_prs():
    tracker = PRTracker()
    tracker.add_pr("test/repo1", "branch1", "url1", "desc1")
    tracker.add_pr("test/repo2", "branch2", "url2", "desc2")

    prs = tracker.get_all_prs()
    assert len(prs) == 2


def test_print_pr_summary_no_prs(capsys):
    tracker = PRTracker()
    print_pr_summary(tracker, dry_run=False)

    captured = capsys.readouterr()
    assert "No PRs were created" in captured.out


def test_print_pr_summary_with_prs_dry_run(capsys):
    tracker = PRTracker()
    tracker.add_pr("rstudio/rstudio-com", "test-branch", "https://example.com/pr/1", "rstudio.com builds metadata")
    tracker.add_pr("rstudio/rstudio", "test-branch", "https://example.com/pr/2", "Release notes")

    print_pr_summary(tracker, dry_run=True)

    captured = capsys.readouterr()
    assert "DRY-RUN SUMMARY" in captured.out
    assert "Metadata & Configuration" in captured.out
    assert "Documentation" in captured.out
    assert "rstudio/rstudio-com" in captured.out
    assert "rstudio/rstudio" in captured.out
    assert "NEXT STEPS (Dry-Run Mode):" in captured.out


def test_print_pr_summary_with_prs_normal(capsys):
    tracker = PRTracker()
    tracker.add_pr("rstudio/latest-builds", "test-branch", "https://example.com/pr/1", "Dailies release page")

    print_pr_summary(tracker, dry_run=False)

    captured = capsys.readouterr()
    assert "RELEASE SUMMARY" in captured.out
    assert "Release Links" in captured.out
    assert "NEXT STEPS (Normal Mode):" in captured.out


# **********************************
# BRANCH NAME TESTS
# **********************************


@pytest.mark.parametrize(
    ("release", "expected"),
    [
        pytest.param("2024.12.0+100.pro1", "workbench-ide-2024.12.0-rstudio-dash-com", id="valid"),
        pytest.param("2023.03.0+386.pro2", "workbench-ide-2023.03.0-rstudio-dash-com", id="valid2"),
    ],
)
def test_get_rstudio_dash_com_branch_name(release, expected):
    assert get_rstudio_dash_com_branch_name(release) == expected


@pytest.mark.parametrize(
    ("release", "expected"),
    [
        pytest.param("2024.12.0+100.pro1", "workbench-ide-2024.12.0-release-notes", id="valid"),
        pytest.param("2023.03.0+386.pro2", "workbench-ide-2023.03.0-release-notes", id="valid2"),
    ],
)
def test_get_rstudio_branch_name(release, expected):
    assert get_rstudio_branch_name(release) == expected


@pytest.mark.parametrize(
    ("release", "expected"),
    [
        pytest.param("2024.12.0+100.pro1", "workbench-2024.12.0-admin-guide-updates", id="valid"),
        pytest.param("2023.03.0+386.pro2", "workbench-2023.03.0-admin-guide-updates", id="valid2"),
    ],
)
def test_get_rstudio_pro_admin_guide_branch_name(release, expected):
    assert get_rstudio_pro_admin_guide_branch_name(release) == expected


@pytest.mark.parametrize(
    ("release", "expected"),
    [
        pytest.param("2024.12.0+100.pro1", "workbench-ide-2024.12.0-docs", id="valid"),
        pytest.param("2023.03.0+386.pro2", "workbench-ide-2023.03.0-docs", id="valid2"),
    ],
)
def test_get_docs_branch_name(release, expected):
    assert get_docs_branch_name(release) == expected


@pytest.mark.parametrize(
    ("release", "expected"),
    [
        pytest.param("2024.12.0+100.pro1", "workbench-ide-2024.12.0-rstudio-aws-main", id="valid"),
        pytest.param("2023.03.0+386.pro2", "workbench-ide-2023.03.0-rstudio-aws-main", id="valid2"),
    ],
)
def test_get_rstudio_aws_main_branch_name(release, expected):
    assert get_rstudio_aws_main_branch_name(release) == expected


@pytest.mark.parametrize(
    ("release", "expected"),
    [
        pytest.param("2024.12.0+100.pro1", "2024.12.0+100.pro1-release", id="valid"),
        pytest.param("2023.03.0+386.pro2", "2023.03.0+386.pro2-release", id="valid2"),
    ],
)
def test_get_rstudio_latest_builds_branch_name(release, expected):
    assert get_rstudio_latest_builds_branch_name(release) == expected


# **********************************
# RSTUDIO-DASH-COM TESTS
# **********************************


def test_rstudio_dash_com_clone():
    output_writer = mock_output_writer()
    local_repo = LocalRepo("test/repo", "main")
    local_repo.clone = MagicMock()

    rstudio_dash_com_clone(output_writer, 1, local_repo)

    output_writer.begin.assert_called_once_with(1, f"Cloning {local_repo.repo}")
    local_repo.clone.assert_called_once_with()


def test_rstudio_dash_com_checkout():
    output_writer = mock_output_writer()
    local_repo = LocalRepo("test/repo", "main")
    local_repo.checkout_new_branch = MagicMock()
    head_commit = "abc123"
    local_repo.get_commit = MagicMock(return_value=head_commit)

    release = "2024.12.0+100.pro1"
    rstudio_dash_com_checkout(output_writer, 1, local_repo, release)

    expected_branch_name = get_rstudio_dash_com_branch_name(release)
    output_writer.begin.assert_called_once_with(
        1, f"Creating branch {expected_branch_name}"
    )
    local_repo.checkout_new_branch.assert_called_once_with(
        expected_branch_name, head_commit
    )
    output_writer.success.assert_called_once_with()


def test_rstudio_dash_com_update_builds():
    output_writer = mock_output_writer()
    release = "2024.12.0+100.pro1"

    builds_input = b"""rstudio:
  open_source:
    stable:
      desktop:
        ver: 2023.03.0+386.pro1
      server:
        ver: 2023.03.0+386.pro1
    preview:
      ver: 2023.03.0+386.pro1
  pro:
    stable:
      desktop:
        ver: 2023.03.0+386.pro1
      server:
        ver: 2023.03.0+386.pro1
      session:
        ver: 2023.03.0+386.pro1
"""

    expected = {
        "rstudio": {
            "open_source": {
                "stable": {
                    "desktop": {"ver": release},
                    "server": {"ver": release}
                },
                "preview": {"ver": release}
            },
            "pro": {
                "stable": {
                    "desktop": {"ver": release},
                    "server": {"ver": release},
                    "session": {"ver": release}
                }
            }
        }
    }

    local_repo = LocalRepo("test/repo", "main")
    tmp = tempfile.NamedTemporaryFile(delete=False, mode='w+b')
    try:
        tmp.write(builds_input)
        tmp.close()
        local_repo.file_path = MagicMock(return_value=tmp.name)
        rstudio_dash_com_update_builds(output_writer, 1, local_repo, release)

        with open(tmp.name, 'r') as f:
            actual = yaml.safe_load(f)

        assert expected == actual
    finally:
        import os
        os.unlink(tmp.name)

    output_writer.begin.assert_called_once_with(1, f"Updating {DASH_COM_BUILDS_PATH}")
    output_writer.success.assert_called_once_with()


def test_rstudio_dash_com_open_pr_with_tracker():
    output_writer = mock_output_writer()
    html_url = "https://github.com/test/repo/pull/1"
    local_repo = LocalRepo("test/repo", "main")
    local_repo.open_pull_request = MagicMock(return_value={"html_url": html_url})
    tracker = PRTracker()

    release = "2024.12.0+100.pro1"
    rstudio_dash_com_open_pr(output_writer, 1, local_repo, release, pr_tracker=tracker)

    prs = tracker.get_all_prs()
    assert len(prs) == 1
    assert prs[0]["url"] == html_url
    assert prs[0]["description"] == "rstudio.com builds metadata"


# **********************************
# RSTUDIO RELEASE NOTES TESTS
# **********************************


def test_rstudio_checkout_hash_normal_mode():
    output_writer = mock_output_writer()
    local_repo = LocalRepo("test/repo", "main")
    local_repo.checkout_branch = MagicMock()
    os_tag_commit = "abc123def456"

    rstudio_checkout_hash(output_writer, 1, local_repo, os_tag_commit, dry_run=False)

    output_writer.begin.assert_called_once_with(1, f"Checking out commit {os_tag_commit}")
    local_repo.checkout_branch.assert_called_once_with(os_tag_commit)
    output_writer.success.assert_called_once()


def test_rstudio_checkout_hash_dry_run():
    output_writer = mock_output_writer()
    local_repo = LocalRepo("test/repo", "main")
    local_repo.checkout_branch = MagicMock()
    os_tag_commit = "abc123def456"

    rstudio_checkout_hash(output_writer, 1, local_repo, os_tag_commit, dry_run=True)

    output_writer.begin.assert_called_once()
    assert "skipped in dry-run" in output_writer.begin.call_args[0][1]
    local_repo.checkout_branch.assert_not_called()
    output_writer.success.assert_called_once_with("[SKIPPED]")


def test_rstudio_update_release_notes():
    output_writer = mock_output_writer()
    release = "2024.12.0+100.pro1"
    current_release_branch = "test-flower"

    # Create temp files for release notes and news file
    release_notes_tmp = tempfile.NamedTemporaryFile(delete=False, mode='w')
    news_tmp = tempfile.NamedTemporaryFile(delete=False, mode='w')

    try:
        # Write initial content
        release_notes_tmp.write(
            'This page provides the release notes associated with each release of RStudio and Posit Workbench. '
            'Please contact customer support (<a href="mailto:support@posit.co">support@posit.co</a>) for questions '
            'about the described changes.\n'
        )
        release_notes_tmp.close()

        news_tmp.write("Release Notes\n\nNew feature 1\nNew feature 2\n")
        news_tmp.close()

        local_repo = LocalRepo("test/repo", "main")

        def file_path_side_effect(path: str) -> str:
            if "index.qmd" in path:
                return release_notes_tmp.name
            else:
                return news_tmp.name

        local_repo.file_path = MagicMock(side_effect=file_path_side_effect)

        rstudio_update_release_notes(output_writer, 1, local_repo, release, current_release_branch)

        with open(release_notes_tmp.name, 'r') as f:
            content = f.read()

        assert "## 2024.12.0" in content
        assert "test flower" in content.lower()  # current_release_branch_pretty converts "test-flower" to "Test Flower"
        assert "New feature 1" in content

    finally:
        import os
        os.unlink(release_notes_tmp.name)
        os.unlink(news_tmp.name)

    output_writer.begin.assert_called_once_with(1, f"Updating {RSTUDIO_RELEASE_NOTES_PATH}")
    output_writer.success.assert_called_once_with()


# **********************************
# RSTUDIO-PRO ADMIN GUIDE TESTS
# **********************************


def test_rstudio_pro_update_admin_guide_slurm_integration():
    output_writer = mock_output_writer()
    release = "2024.12.0+100.pro1"
    current_release_branch = "test-flower"

    slurm_tmp = tempfile.NamedTemporaryFile(delete=False, mode='w')
    try:
        slurm_tmp.write("Some content\nexport PWB_VERSION=2023.03.0-386.pro1\nMore content\n")
        slurm_tmp.close()

        local_repo = LocalRepo("test/repo", "main")
        local_repo.file_path = MagicMock(return_value=slurm_tmp.name)

        rstudio_pro_update_admin_guide_slurm_integration(output_writer, 1, local_repo, release, current_release_branch)

        with open(slurm_tmp.name, 'r') as f:
            content = f.read()

        assert "export PWB_VERSION=2024.12.0-100.pro1" in content
        assert "2023.03.0" not in content

    finally:
        import os
        os.unlink(slurm_tmp.name)

    output_writer.begin.assert_called_once()
    output_writer.success.assert_called_once_with()


# **********************************
# DOCS.RSTUDIO.COM TESTS
# **********************************


def test_rstudio_docs_update_vars():
    output_writer = mock_output_writer()
    release = "2024.12.0+100.pro1"

    contents = b"""rsp:
  version: 2023.03.0+386.pro1
  fileversion: 2023.03.0-386.pro1
  versionNumber: 2023.03.0
"""

    expected = {
        "rsp": {
            "version": "2024.12.0+100.pro1",
            "fileversion": "2024.12.0-100.pro1",
            "versionNumber": "2024.12.0",
        },
    }

    local_repo = LocalRepo("test/repo", "main")
    tmp = tempfile.NamedTemporaryFile(delete=False, mode='w+b')
    try:
        tmp.write(contents)
        tmp.close()
        local_repo.file_path = MagicMock(return_value=tmp.name)
        rstudio_docs_update_vars(output_writer, 1, local_repo, release)

        with open(tmp.name, 'r') as f:
            actual = yaml.safe_load(f)

        assert expected == actual
    finally:
        import os
        os.unlink(tmp.name)

    output_writer.begin.assert_called_once_with(1, f"Updating {DOCS_VARS_PATH}")
    output_writer.success.assert_called_once_with()


# **********************************
# AWS-MAIN TESTS
# **********************************


def test_rstudio_aws_main_update_redirects():
    output_writer = mock_output_writer()
    release = "2024.12.0+100.pro1"

    redirects_tmp = tempfile.NamedTemporaryFile(delete=False, mode='w')
    try:
        redirects_tmp.write('[\n  {\n    "workbench_version": "2023.03.0"\n  }\n]\n')
        redirects_tmp.close()

        local_repo = LocalRepo("test/repo", "main")
        local_repo.file_path = MagicMock(return_value=redirects_tmp.name)

        rstudio_aws_main_update_redirects(output_writer, 1, local_repo, release)

        with open(redirects_tmp.name, 'r') as f:
            content = f.read()

        assert "2024.12.0" in content
        assert "100" in content  # build number
        assert "1" in content    # pro number

    finally:
        import os
        os.unlink(redirects_tmp.name)

    output_writer.begin.assert_called_once()
    output_writer.success.assert_called_once_with()


# **********************************
# LATEST-BUILDS TESTS
# **********************************


def test_rstudio_latest_builds_create_release_file():
    output_writer = mock_output_writer()
    release = "2024.12.0+100.pro1"
    current_release_branch = "test-flower"

    local_repo = LocalRepo("test/repo", "main")

    import tempfile
    import os
    tmpdir = tempfile.mkdtemp()
    try:
        # Mock file_path to return tmpdir with trailing slash for string concatenation
        local_repo.file_path = MagicMock(return_value=tmpdir + "/")

        rstudio_latest_builds_create_release_file(output_writer, 1, local_repo, current_release_branch, release)

        # Check that file was created
        expected_path = os.path.join(tmpdir, f"content/rstudio/{current_release_branch}/release/{release}.md")
        assert os.path.exists(expected_path)

        with open(expected_path, 'r') as f:
            content = f.read()

        assert release in content
        assert "2024.12.0" in content

    finally:
        import shutil
        shutil.rmtree(tmpdir)

    output_writer.begin.assert_called_once()
    output_writer.success.assert_called_once_with()


# **********************************
# TAGGING TESTS
# **********************************


def test_rstudio_check_tag_commit_normal_mode():
    output_writer = mock_output_writer()
    local_repo = LocalRepo("test/repo", "main")
    tagname = "v2024.12.0+100.pro1"
    os_tag_commit = "abc123"
    release = "2024.12.0+100.pro1"

    rstudio_check_tag_commit(output_writer, 1, local_repo, tagname, os_tag_commit, release, dry_run=False)

    output_writer.begin.assert_called_once()
    output_writer.success.assert_called_once()


def test_rstudio_check_tag_commit_dry_run():
    output_writer = mock_output_writer()
    local_repo = LocalRepo("test/repo", "main")
    tagname = "v2024.12.0+100.pro1"
    os_tag_commit = "abc123"
    release = "2024.12.0+100.pro1"

    rstudio_check_tag_commit(output_writer, 1, local_repo, tagname, os_tag_commit, release, dry_run=True)

    output_writer.begin.assert_called_once()
    assert "skipped in dry-run" in output_writer.begin.call_args[0][1]
    output_writer.success.assert_called_once_with("[SKIPPED]")


def test_rstudio_tag_dry_run():
    output_writer = mock_output_writer()
    local_repo = LocalRepo("test/repo", "main")
    local_repo.create_tag = MagicMock()
    tagname = "v2024.12.0+100.pro1"

    rstudio_tag(output_writer, 1, local_repo, tagname, dry_run=True)

    local_repo.create_tag.assert_not_called()
    output_writer.success.assert_called_once_with("[SKIPPED]")


def test_rstudio_tag_normal_mode():
    output_writer = mock_output_writer()
    local_repo = LocalRepo("test/repo", "main")
    local_repo.create_tag = MagicMock()
    tagname = "v2024.12.0+100.pro1"

    rstudio_tag(output_writer, 1, local_repo, tagname, dry_run=False)

    local_repo.create_tag.assert_called_once()
    output_writer.success.assert_called_once()


def test_rstudio_push_tag_dry_run():
    output_writer = mock_output_writer()
    local_repo = LocalRepo("test/repo", "main")
    local_repo.push_tags = MagicMock()
    tagname = "v2024.12.0+100.pro1"

    rstudio_push_tag(output_writer, 1, local_repo, tagname, dry_run=True)

    local_repo.push_tags.assert_not_called()
    output_writer.success.assert_called_once_with("[SKIPPED]")


# **********************************
# ESCROW TESTS
# **********************************


def test_escrow_source_code_dry_run():
    output_writer = mock_output_writer()

    with patch('publish_release_v2.run_jenkins_build') as mock_jenkins:
        escrow_source_code(output_writer, 1, "user", "token", "v2024.12.0+100.pro1", dry_run=True)

        output_writer.begin.assert_called_once()
        assert "dry-run" in output_writer.begin.call_args[0][1]

        # Verify Jenkins was called with dryRun=True
        assert mock_jenkins.call_args[1]['dryRun'] == True


def test_escrow_source_code_normal_mode():
    output_writer = mock_output_writer()

    with patch('publish_release_v2.run_jenkins_build') as mock_jenkins:
        escrow_source_code(output_writer, 1, "user", "token", "v2024.12.0+100.pro1", dry_run=False)

        output_writer.begin.assert_called_once()
        assert "dry-run" not in output_writer.begin.call_args[0][1]

        # Verify Jenkins was called with dryRun=False
        assert mock_jenkins.call_args[1]['dryRun'] == False
