import pytest
import os
import responses
from responses import matchers

from unittest.mock import MagicMock

from release_common import (
    abbrev_sha,
    github_api_url,
    github_html_url,
    LocalRepo,
)

from build_release import (
    discover_commit_build,
    get_next_release,
    check_working_dir,
    check_blockers,
    git_fetch,
    check_duplicate_tag,
    tag_release,
    push_tag,
    _release_prep_branch,
    checkout_release_branch,
    commit_release_news_updates,
    push_release_branch,
    open_release_pr,
    check_news_not_empty,
    wait_for_commit_build,
    close_milestone,
    open_next_milestone,
    announce_release_build_start,
    discover_tagged_build,
    wait_for_tagged_build,
    add_unreleased_to_news,
    commit_unreleased_news_updates,
    set_news_headers,
    deploy_to_bookdown,
    wait_for_release_pull_request_to_merge,
    announce_release_build_complete,
    STEPS,
    BLOCKING_ISSUES_PATH,
    NEWS_FILES,
    CI_WORKFLOW_NAME,
    tidy_news_file,
    tidy_cloud_news_file,
)

from test_helpers import mock_output_writer, read_testdata_file


@pytest.mark.parametrize(
    ("release", "expected"),
    [
        pytest.param("1999.12.0", "2000.01.0", id="edition_release"),
        pytest.param("1999.12.1", "2000.01.0", id="edition_hotpatch"),
    ],
)
def test_get_next_release(release, expected):
    assert get_next_release(release) == expected


@pytest.mark.parametrize(("origin"), ["https://test/repo.git", "https://test/repo"])
def test_check_working_dir_success(origin):

    output_writer = mock_output_writer()
    local_repo = LocalRepo("test/repo", "main")
    local_repo.get_origin = MagicMock(return_value=origin)

    check_working_dir(output_writer, 1, local_repo)
    output_writer.begin.assert_called_once_with(1, "Checking the working directory")
    output_writer.success.assert_called_once_with(os.getcwd())


@pytest.mark.parametrize(("origin"), ["https://invalid.git", "https://invalid"])
def test_check_working_dir_failure(origin):
    output_writer = mock_output_writer()
    local_repo = LocalRepo("test/repo", "main")
    local_repo.get_origin = MagicMock(return_value=origin)

    check_working_dir(output_writer, 1, local_repo)
    output_writer.begin.assert_called_once_with(1, "Checking the working directory")
    output_writer.failure.assert_called_once_with(
        "Your working directory does not appear to be a clone of test/repo"
    )


@responses.activate
def test_check_blockers_success():
    output_writer = mock_output_writer()
    local_repo = LocalRepo("test/repo", "main")

    responses.get(github_api_url(local_repo.repo, BLOCKING_ISSUES_PATH), json=[])

    check_blockers(output_writer, 1, "github_token", local_repo)

    output_writer.begin.assert_called_once_with(1, "Checking for blocking issues")
    output_writer.success.assert_called_once_with()


@responses.activate
def test_check_blockers_connection_error():
    output_writer = mock_output_writer()
    local_repo = LocalRepo("test/repo", "main")

    responses.get(github_api_url(local_repo.repo, BLOCKING_ISSUES_PATH), status=404)

    check_blockers(output_writer, 1, "github_token", local_repo)

    output_writer.begin.assert_called_once_with(1, "Checking for blocking issues")
    output_writer.failure.assert_called_once()


@responses.activate
def test_check_blockers_exist_failure():
    output_writer = mock_output_writer()
    local_repo = LocalRepo("test/repo", "main")

    responses.get(
        github_api_url(local_repo.repo, BLOCKING_ISSUES_PATH),
        json=[
            {"html_url": "https://test.url", "title": "Test Title"},
            {"html_url": "https://test2.url", "title": "Test Title 2"},
        ],
    )

    check_blockers(output_writer, 1, "github_token", local_repo)

    output_writer.begin.assert_called_once_with(1, "Checking for blocking issues")

    expected_failure_msg = """There are blocking issues. They must be fixed before releasing.
https://test.url  Test Title
https://test2.url  Test Title 2"""

    output_writer.failure.assert_called_once_with(expected_failure_msg)


def test_git_fetch():
    output_writer = mock_output_writer()

    local_repo = LocalRepo("test/repo", "main")
    local_repo.fetch = MagicMock()

    git_fetch(output_writer, 1, local_repo)

    output_writer.begin.assert_called_once_with(1, "Fetching latest changes")
    local_repo.fetch.assert_called_once()
    output_writer.success.assert_called_once()


def test_check_duplicate_tag_failure():
    output_writer = mock_output_writer()

    local_repo = LocalRepo("test/repo", "main")
    local_repo.has_tag = MagicMock(return_value=True)

    tagname = "tagname"

    check_duplicate_tag(output_writer, 1, local_repo, tagname)

    output_writer.begin.assert_called_once_with(
        1, f"Ensuring tag {tagname} is available"
    )
    local_repo.has_tag.assert_called_once_with(tagname)
    output_writer.failure.assert_called_once_with(f"Tag {tagname} is already in use.")


def test_check_duplicate_tag_success():
    output_writer = mock_output_writer()

    local_repo = LocalRepo("test/repo", "main")
    local_repo.has_tag = MagicMock(return_value=False)

    tagname = "tagname"

    check_duplicate_tag(output_writer, 1, local_repo, tagname)

    output_writer.begin.assert_called_once_with(
        1, f"Ensuring tag {tagname} is available"
    )
    local_repo.has_tag.assert_called_once_with(tagname)
    output_writer.success.assert_called_once()


def test_tag_release():
    output_writer = mock_output_writer()

    local_repo = LocalRepo("test/repo", "main")
    local_repo.create_tag = MagicMock()

    tagname = "tagname"

    tag_release(output_writer, 1, local_repo, tagname)

    output_writer.begin.assert_called_once_with(1, f"Tagging release {tagname}")
    local_repo.create_tag.assert_called_once_with(tagname, "HEAD", f"Release {tagname}")
    output_writer.success.assert_called_once()


def test_release_prep_branch():
    assert "release-prep-2000.01.0" == _release_prep_branch("2000.01.0")


def test_checkout_release_branch():
    output_writer = mock_output_writer()

    local_repo = LocalRepo("test/repo", "main")
    local_repo.checkout_new_branch = MagicMock()

    release = "2000.01.0"
    commit = "12345"
    branch_name = _release_prep_branch(release)

    checkout_release_branch(output_writer, 1, local_repo, release, commit)

    output_writer.begin.assert_called_once_with(
        1, f"Checking out {branch_name} at {commit}"
    )
    local_repo.checkout_new_branch.assert_called_once_with(branch_name, commit)
    output_writer.success.assert_called_once()


def test_commit_release_news_updates():
    output_writer = mock_output_writer()

    local_repo = LocalRepo("test/repo", "main")
    local_repo.commit_files = MagicMock()

    release = "2000.01.0"

    commit_release_news_updates(output_writer, 1, local_repo, release)

    output_writer.begin.assert_called_once_with(1, "Committing NEWS update")
    local_repo.commit_files.assert_called_once_with(
        NEWS_FILES, f"Add NEWS heading for {release}"
    )


def test_push_release_branch():
    output_writer = mock_output_writer()

    local_repo = LocalRepo("test/repo", "main")
    local_repo.push_current_branch = MagicMock()

    push_release_branch(output_writer, 1, local_repo)

    output_writer.begin.assert_called_once_with(1, f"Pushing {local_repo.repo}")
    local_repo.push_current_branch.assert_called_once()
    output_writer.success.assert_called_once()


def test_open_release_pr():
    output_writer = mock_output_writer()

    local_repo = LocalRepo("test/repo", "main")
    html_url = "https://html.url"
    local_repo.open_pull_request = MagicMock(return_value={"html_url": html_url})

    release = "2000.01.0"
    open_release_pr(output_writer, 1, local_repo, release)

    output_writer.begin.assert_called_once_with(1, f"Opening PR for {local_repo.repo}")
    local_repo.open_pull_request.assert_called_once_with(
        f"Merge {release} release branch"
    )
    output_writer.success.assert_called_once_with(html_url)


def test_push_tag():
    output_writer = mock_output_writer()

    local_repo = LocalRepo("test/repo", "main")
    local_repo.push_tags = MagicMock()

    tagname = "tagname"
    tag_url = github_html_url(local_repo.repo, "releases/tag", tagname)

    push_tag(output_writer, 1, local_repo, "tagname")

    output_writer.begin.assert_called_once_with(1, "Pushing the tag to github")
    local_repo.push_tags.assert_called_once()
    output_writer.success.assert_called_once_with(f"Tag {tagname}: {tag_url}")


@responses.activate
def test_discover_commit_build_failure():

    output_writer = mock_output_writer()

    local_repo = LocalRepo("test/repo", "main")

    responses.get(
        github_api_url(local_repo.repo, "/actions/runs?event=push&per_page=100"),
        json={"workflow_runs": []},
    )

    commit = "1234567890"
    discover_commit_build(output_writer, 1, "github_token", local_repo, commit)

    output_writer.begin.assert_called_once_with(
        1,
        "Discovering GitHub build on commit {commit}".format(commit=abbrev_sha(commit)),
    )
    output_writer.failure.assert_called_once_with(
        f"Could not find a build for commit {commit} on main"
    )


@responses.activate
def test_discover_commit_build_success():

    output_writer = mock_output_writer()

    local_repo = LocalRepo("test/repo", "main")

    commit = "1234567890"

    html_url = "https://html.url"
    run_number = 10
    responses.get(
        github_api_url(local_repo.repo, "/actions/runs?event=push&per_page=100"),
        json={
            "workflow_runs": [
                {
                    "run_number": run_number,
                    "name": CI_WORKFLOW_NAME,
                    "head_sha": "n/a",
                    "head_branch": commit,
                    "html_url": html_url,
                }
            ]
        },
    )

    commit = "1234567890"
    discover_commit_build(output_writer, 1, "github_token", local_repo, commit)

    output_writer.begin.assert_called_once_with(
        1,
        "Discovering GitHub build on commit {commit}".format(commit=abbrev_sha(commit)),
    )
    output_writer.success.assert_called_once_with(f"Build {run_number}: {html_url}")


@responses.activate
def test_deploy_to_bookdown():
    """Verifies that the deploy is performed when the 'past' argument is False."""
    output_writer = mock_output_writer()
    local_repo = LocalRepo("test/repo", "main")

    path = "/actions/workflows/bookdown.yml/dispatches"
    data = {
        "ref": "the_tag",
        "inputs": {
            "version": "the_release",
            "dry_run": "0",
        },
    }
    responses.post(
        github_api_url(local_repo.repo, path),
        match=[
            matchers.json_params_matcher(data),
        ],
        json={},
    )

    past = False
    deploy_to_bookdown(
        output_writer, 1, "github_token", local_repo, "the_release", "the_tag", past
    )

    output_writer.begin.assert_called_once_with(
        1,
        "Deploying release build to bookdown servers",
    )
    output_writer.success.assert_called_once_with()


@responses.activate
def test_deploy_to_bookdown_skipped():
    """Verifies that the deploy is skipped when the 'past' argument is True."""
    output_writer = mock_output_writer()
    local_repo = LocalRepo("test/repo", "main")

    past = True
    deploy_to_bookdown(
        output_writer, 1, "github_token", local_repo, "the_release", "the_tag", past
    )

    output_writer.begin.assert_called_once_with(
        1,
        "Deploying release build to bookdown servers",
    )
    output_writer.success.assert_called_once_with("(skipped)")


def test_validate_build_release_steps():
    """Verifies that the STEPS used by build_release match the expected set of steps"""

    expected_steps = [
        check_working_dir,
        check_blockers,
        git_fetch,
        check_duplicate_tag,
        check_news_not_empty,
        discover_commit_build,
        wait_for_commit_build,
        close_milestone,
        open_next_milestone,
        announce_release_build_start,
        checkout_release_branch,
        set_news_headers,
        tidy_news_file,
        tidy_cloud_news_file,
        commit_release_news_updates,
        tag_release,
        push_tag,
        add_unreleased_to_news,
        commit_unreleased_news_updates,
        push_release_branch,
        open_release_pr,
        discover_tagged_build,
        wait_for_tagged_build,
        deploy_to_bookdown,
        wait_for_release_pull_request_to_merge,
        announce_release_build_complete,
    ]

    assert expected_steps == STEPS


def test_tidy_news_file():

    output_writer = mock_output_writer()
    local_repo = LocalRepo(repo="test/repo", main="main")

    expected_input_news_file = read_testdata_file(
        "documentation/expected_input_NEWS.md"
    )
    expected_output_news_file = read_testdata_file(
        "documentation/expected_output_NEWS.md"
    )

    with open(local_repo.path + "/NEWS.md", mode="w") as writer:
        writer.write(expected_input_news_file)

    tidy_news_file(output_writer, 1, local_repo)

    output_news_file = None

    with open(local_repo.path + "/NEWS.md", mode="r") as reader:
        output_news_file = reader.read()

    # introducing some tight coupling between expected output and actual output
    assert output_news_file is not None
    assert output_news_file == expected_output_news_file


def test_tidy_cloud_news_file():

    output_writer = mock_output_writer()
    local_repo = LocalRepo(repo="test/repo", main="main")

    expected_input_news_file = read_testdata_file(
        "documentation/expected_input_NEWS.cloud.md"
    )
    expected_output_news_file = read_testdata_file(
        "documentation/expected_output_NEWS.cloud.md"
    )

    with open(local_repo.path + "/NEWS.cloud.md", mode="w") as writer:
        writer.write(expected_input_news_file)

    tidy_cloud_news_file(output_writer, 1, local_repo)

    output_news_file = None

    with open(local_repo.path + "/NEWS.cloud.md", mode="r") as reader:
        output_news_file = reader.read()

    # introducing some tight coupling between expected output and actual output
    assert output_news_file is not None
    assert output_news_file == expected_output_news_file
