#!/usr/bin/env python3
import pytest
import tempfile
import yaml

from unittest.mock import MagicMock

from publish_release import (
    STEPS,
    # CONSTANTS
    DOCS_VARS_PATH,
    DOCS_PREVIOUS_VERSIONS_PATH,
    DOCS_UPGRADE_PROCEDURES_PATH,
    DOCS_FILES,
    DOCS_PR_TEMPLATE,
    DASH_COM_BUILDS_PATH,
    DASH_COM_FILES,
    DASH_COM_PR_TEMPLATE,
    get_rstudio_dash_com_branch_name,
    # DOCS
    rstudio_docs_clone,
    get_docs_branch_name,
    rstudio_docs_checkout,
    rstudio_docs_update_vars,
    rstudio_docs_update_previous_versions,
    rstudio_docs_update_upgrade_procedures,
    rstudio_docs_commit,
    rstudio_docs_push,
    rstudio_docs_open_pr,
    # RSTUDIO-DASH-COM
    rstudio_dash_com_checkout,
    rstudio_dash_com_clone,
    rstudio_dash_com_update_builds,
    rstudio_dash_com_commit,
    rstudio_dash_com_push,
    rstudio_dash_com_open_pr,
    release_date,
    #announce_release_publishing_start,
    #promote_docs_dryrun,
    #promote_docs_real,
    #escrow_source_code_dryrun,
    #escrow_source_code,
    wait_for_pull_requests_to_merge,
    run_jenkins_download_dryrun,
    run_jenkins_download_real,
    extract_news_content,
    #verify_docs_installation_page,
    #announce_release_publishing_complete,
)

from release_common import LocalRepo
from test_helpers import mock_output_writer, read_testdata_file


def test_extract_news_content_with_release_notes_header():
    content = """## RStudio 2026.04.0 "Globemaster Allium" Release Notes

### New
- Item 1
"""
    result = extract_news_content(content)
    assert '## RStudio 2026.04.0 "Globemaster Allium" Release Notes' not in result
    assert "### New" in result


def test_extract_news_content_without_release_notes_header():
    content = """Some header

### New
- Item 1
"""
    result = extract_news_content(content)
    assert "### New" in result


# **********************************
# DOCS
# **********************************


def test_rstudio_docs_clone():
    output_writer = mock_output_writer()

    local_repo = LocalRepo("test/repo", "main")
    local_repo.clone = MagicMock()

    rstudio_docs_clone(output_writer, 1, local_repo)

    output_writer.begin.assert_called_once_with(1, f"Cloning {local_repo.repo}")
    local_repo.clone.assert_called_once_with()


@pytest.mark.parametrize(
    ("release", "expected"),
    [
        pytest.param("", "workbench-ide--docs", id="empty_string"),
        pytest.param("x.x.x.x", "workbench-ide-x.x.x.x-docs", id="valid"),
        pytest.param("9999.99.9+999.pro9", "workbench-ide-9999.99.9-docs", id="valid")
    ],
)
def test_get_docs_branch_name(release, expected):
    assert get_docs_branch_name(release) == expected


def test_rstudio_docs_checkout():
    output_writer = mock_output_writer()

    local_repo = LocalRepo("test/repo", "main")
    local_repo.checkout_new_branch = MagicMock()
    head_commit = "12345"
    local_repo.get_commit = MagicMock(return_value=head_commit)

    release = "9999.99.9+999.pro9"
    rstudio_docs_checkout(output_writer, 1, local_repo, release)

    expected_branch_name = get_docs_branch_name(release)
    output_writer.begin.assert_called_once_with(
        1, f"Creating branch {expected_branch_name}"
    )
    local_repo.checkout_new_branch.assert_called_once_with(
        expected_branch_name, head_commit
    )
    output_writer.success.assert_called_once_with()


def test_rstudio_docs_update_vars():
    output_writer = mock_output_writer()

    release = "9999.99.9+999.pro9"

    contents = b"""rsp:
  version: 2023.03.0+386.pro1
  fileversion: 2023.03.0-386.pro1
"""

    expected = {
        "rsp": {
            "version": "9999.99.9+999.pro9",
            "fileversion": "9999.99.9-999.pro9",
        },
    }

    local_repo = LocalRepo("test/repo", "main")

    tmp = tempfile.NamedTemporaryFile(delete=False)
    try:
        tmp.write(contents)
        tmp.seek(0)
        local_repo.file_path = MagicMock(return_value=tmp.name)
        rstudio_docs_update_vars(output_writer, 1, local_repo, release)

        actual = yaml.safe_load(tmp.read())

        assert expected == actual
    finally:
        tmp.close()

    output_writer.begin.assert_called_once_with(1, f"Updating {DOCS_VARS_PATH}")
    output_writer.success.assert_called_once_with()


def test_rstudio_docs_update_vars_error():
    """Confirm that we show a failure in an error state (ex. the file does not exist)"""

    output_writer = mock_output_writer()

    local_repo = LocalRepo("test/repo", "main")
    local_repo.file_path = MagicMock(return_value="an/invalid/path.yml")

    rstudio_docs_update_vars(output_writer, 1, local_repo, "9999.99.9+999.pro9")

    output_writer.begin.assert_called_once_with(1, f"Updating {DOCS_VARS_PATH}")
    output_writer.failure.assert_called_once()


def test_rstudio_docs_update_previous_versions():

    output_writer = mock_output_writer()

    prev_ver_input = read_testdata_file("docs-previous-versions/input.md")
    prev_ver_expected_output = read_testdata_file(
        "docs-previous-versions/expected-output.md"
    )

    local_repo = LocalRepo("test/repo", "main")

    tmp = tempfile.NamedTemporaryFile(delete=False)
    try:
        tmp.write(str.encode(prev_ver_input))
        tmp.seek(0)

        local_repo.file_path = MagicMock(return_value=tmp.name)

        rstudio_docs_update_previous_versions(output_writer, 1, local_repo)

        assert str.encode(prev_ver_expected_output) == tmp.read()

    finally:
        tmp.close()

    output_writer.begin.assert_called_once_with(
        1, f"Updating {DOCS_PREVIOUS_VERSIONS_PATH}"
    )
    output_writer.success.assert_called_once_with()


def test_rstudio_docs_update_upgrade_procudures():

    output_writer = mock_output_writer()

    upgrade_procedures_input = read_testdata_file("docs-upgrade-procedures/input.md")
    upgrade_procedures_expected_output = read_testdata_file(
        "docs-upgrade-procedures/expected-output.md"
    )

    local_repo = LocalRepo("test/repo", "main")

    tmp = tempfile.NamedTemporaryFile(delete=False)
    try:
        tmp.write(str.encode(upgrade_procedures_input))
        tmp.seek(0)

        local_repo.file_path = MagicMock(return_value=tmp.name)

        release = "9999.99.9+999.pro9"

        rstudio_docs_update_upgrade_procedures(output_writer, 1, local_repo, release)

        assert str.encode(upgrade_procedures_expected_output) == tmp.read()

    finally:
        tmp.close()

    output_writer.begin.assert_called_once_with(
        1, f"Updating {DOCS_UPGRADE_PROCEDURES_PATH}"
    )
    output_writer.success.assert_called_once_with()


def test_rstudio_docs_commit():

    output_writer = mock_output_writer()

    local_repo = LocalRepo("test/repo", "main")
    local_repo.commit_files = MagicMock()

    release = "9999.99.9+999.pro9"
    rstudio_docs_commit(output_writer, 1, local_repo, release)

    output_writer.begin.assert_called_once_with(1, f"Committing {local_repo.repo}")
    local_repo.commit_files.assert_called_once_with(
        DOCS_FILES, f"Bump IDE to version {release}"
    )
    output_writer.success.assert_called_once_with()


def test_rstudio_docs_push():

    output_writer = mock_output_writer()

    local_repo = LocalRepo("test/repo", "main")
    local_repo.push_current_branch = MagicMock()

    rstudio_docs_push(output_writer, 1, local_repo)

    output_writer.begin.assert_called_once_with(1, f"Pushing {local_repo.repo}")
    local_repo.push_current_branch.assert_called_once_with()
    output_writer.success.assert_called_once_with()


def test_rstudio_docs_open_pr():

    output_writer = mock_output_writer()

    html_url = "https://expected.result"
    local_repo = LocalRepo("test/repo", "main")
    local_repo.open_pull_request = MagicMock(return_value={"html_url": html_url})

    release = "9999.99.9+999.pro9"
    body = DOCS_PR_TEMPLATE.format(release=release)
    rstudio_docs_open_pr(output_writer, 1, local_repo, release)

    output_writer.begin.assert_called_once_with(
        1, f"Opening Draft PR for {local_repo.repo}"
    )
    local_repo.open_pull_request.assert_called_once_with(
        f"Bump IDE to version {release}", "main", body, True
    )
    output_writer.success.assert_called_once_with(html_url)


# **********************************
# RSTUDIO-DASH-COM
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
    head_commit = "12345"
    local_repo.get_commit = MagicMock(return_value=head_commit)

    release = "9999.99.9+999.pro9"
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

    builds_input = b"""rstudio:
  open_source:
    preview:
      date: March 16, 2023
      ver: 2023.03.0+386.pro1"""

    release = "9999.99.9+999.pro9"
    date = release_date()

    builds_expected_output = {
        "rstudio": {
            "open_source": {
                "preview": {
                    "date": f"{date}",
                    "ver": f"{release}"
                }
            }
        }
    }

    local_repo = LocalRepo("test/repo", "main")

    tmp = tempfile.NamedTemporaryFile(delete=False)
    try:
        tmp.write(builds_input)
        tmp.seek(0)
        local_repo.file_path = MagicMock(return_value=tmp.name)
        rstudio_dash_com_update_builds(output_writer, 1, local_repo, release)

        assert builds_expected_output == yaml.safe_load(tmp.read())

    finally:
        tmp.close()

    output_writer.begin.assert_called_once_with(1, f"Updating {DASH_COM_BUILDS_PATH}")
    output_writer.success.assert_called_once_with()


def test_rstudio_dash_com_update_builds_failure():
    output_writer = mock_output_writer()

    release = "9999.99.9+999.pro9"

    local_repo = LocalRepo("test/repo", "main")
    local_repo.file_path = MagicMock(return_value="an/invalid/path.yaml")
    rstudio_dash_com_update_builds(output_writer, 1, local_repo, release)

    output_writer.begin.assert_called_once_with(1, f"Updating {DASH_COM_BUILDS_PATH}")
    output_writer.failure.assert_called_once()


def test_rstudio_dash_com_commit():

    output_writer = mock_output_writer()

    local_repo = LocalRepo("test/repo", "main")
    local_repo.commit_files = MagicMock()

    release = "9999.99.9+999.pro9"
    rstudio_dash_com_commit(output_writer, 1, local_repo, release)

    output_writer.begin.assert_called_once_with(1, f"Committing {local_repo.repo}")
    local_repo.commit_files.assert_called_once_with(
        DASH_COM_FILES, f"Bump IDE to version {release}"
    )
    output_writer.success.assert_called_once_with()

    
def test_rstudio_dash_com_push():

    output_writer = mock_output_writer()

    local_repo = LocalRepo("test/repo", "main")
    local_repo.push_current_branch = MagicMock()

    rstudio_dash_com_push(output_writer, 1, local_repo)

    output_writer.begin.assert_called_once_with(1, f"Pushing {local_repo.repo}")
    local_repo.push_current_branch.assert_called_once_with()
    output_writer.success.assert_called_once_with()


def test_rstudio_dash_com_open_pr():

    output_writer = mock_output_writer()

    html_url = "https://expected.result"
    local_repo = LocalRepo("test/repo", "main")
    local_repo.open_pull_request = MagicMock(return_value={"html_url": html_url})

    release = "9999.99.9+999.pro9"
    body = DASH_COM_PR_TEMPLATE.format(release=release)
    rstudio_dash_com_open_pr(output_writer, 1, local_repo, release)

    output_writer.begin.assert_called_once_with(
        1, f"Opening Draft PR for {local_repo.repo}"
    )
    local_repo.open_pull_request.assert_called_once_with(
        f"Bump IDE to version {release}", "main", body, True
    )
    output_writer.success.assert_called_once_with(html_url)
