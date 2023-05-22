from datetime import date
from unittest.mock import create_autospec

import pytest
import responses

from unittest.mock import MagicMock

from release_common import (
    DOCS_VARIABLES_URL,
    clone_repo,
    checkout_branch,
    checkout_new_branch,
    commit_branch,
    push_branch,
    open_pr,
    abbrev_message,
    abbrev_sha,
    end_of_support,
    github_api_url,
    github_boolean,
    github_html_url,
    github_request,
    insert_after,
    insert_before,
    is_hotpatch,
    numstring_boolean,
    read_env_file,
    release_number,
    run_command,
    short_version,
    slack_notification,
    get_previous_public_release,
    get_github_action_run_for_commit,
    get_head_commit,
    EnvFileSyntaxError,
    LocalRepo,
    OutputWriter,
)

from test_helpers import mock_output_writer


def test_get_head_commit():

    local_repo = LocalRepo("test/repo", "main")
    local_repo.get_commit = MagicMock()

    get_head_commit(local_repo)

    local_repo.get_commit.assert_called_once_with("HEAD")


@pytest.mark.parametrize(
    ("repo", "path", "expected"),
    [
        pytest.param(
            "test_repo",
            "?test_path",
            "https://api.github.com/repos/test_repo?test_path",
        ),
    ],
)
def test_github_api_url(repo, path, expected):
    assert github_api_url(repo, path) == expected


def test_github_html_url():
    assert github_html_url("test_repo") == "https://github.com/test_repo/"
    assert (
        github_html_url("test_repo", "param1") == "https://github.com/test_repo/param1"
    )
    assert (
        github_html_url("test_repo", "param1", "param2")
        == "https://github.com/test_repo/param1/param2"
    )


@pytest.mark.parametrize(
    ("b", "expected"),
    [
        pytest.param(True, "true"),
        pytest.param(False, "false"),
    ],
)
def test_github_boolean(b, expected):
    assert github_boolean(b) == expected


@pytest.mark.parametrize(
    ("b", "expected"),
    [
        pytest.param(True, "1"),
        pytest.param(False, "0"),
    ],
)
def test_numstring_boolean(b, expected):
    assert numstring_boolean(b) == expected


@pytest.mark.parametrize(
    ("old_str", "marker", "insert", "expected"),
    [pytest.param("old|", "|", "new", "old|new")],
)
def test_insert_after(old_str, marker, insert, expected):
    assert insert_after(old_str, marker, insert) == expected

@pytest.mark.parametrize(
    ("old_str", "marker", "insert", "expected"),
    [pytest.param("|old", "|", "new", "new|old")],
)
def test_insert_before(old_str, marker, insert, expected):
    assert insert_before(old_str, marker, insert) == expected


@pytest.mark.parametrize(
    ("release", "expected"),
    [
        pytest.param("1999.12.0", False, id="edition_release"),
        pytest.param("1999.12.1", True, id="edition_hotpatch"),
    ],
)
def test_is_hotpatch(release, expected):
    assert is_hotpatch(release) == expected


@pytest.mark.parametrize(
    ("release"),
    [
        pytest.param("abcd", id="not_numeric"),
        pytest.param("1999-12.1", id="dash"),
        pytest.param("1.2.3", id="missing_os_build_number"),
        pytest.param("1.2.3+4", id="missing_pro_suffix"),
    ],
)
def test_release_number_error(release):
    with pytest.raises(ValueError):
        release_number(release)


@pytest.mark.parametrize(
    ("release"),
    [
        pytest.param("1999.12.0+123.pro1", id="edition_release"),
    ],
)
def test_release_number_ok(release):
    assert release_number(release) == release


@pytest.mark.parametrize(
    ("release", "expected"),
    [
        pytest.param("1999.12.0+123.pro1", "1999.12.0", id="edition_release"),
    ],
)
def test_short_version(release, expected):
    assert short_version(release) == expected


@pytest.mark.parametrize(
    ("short_release", "expected"),
    [
        pytest.param("2020.06", date(2021, 12, 31), id="no_year_wrap"),
        pytest.param("2020.07", date(2022, 1, 31), id="year_wrap"),
        pytest.param("2021.08", date(2023, 2, 28), id="not_leap_day"),
        pytest.param("2022.08", date(2024, 2, 29), id="leap_day"),
    ],
)
def test_end_of_support(short_release, expected):
    assert end_of_support(short_release) == expected


def test_read_env_file(tmpdir):
    file = tmpdir.mkdir("release-scripts-test").join("release.env")
    file.write(
        """# this is a test comment
    key1=value1
    key2=value2
    # another comment with space before an EOL blank line with space
    """
    )
    bindings = read_env_file(file.realpath())
    assert bindings["key1"] == "value1"
    assert bindings["key2"] == "value2"
    assert len(bindings) == 2

    file2 = tmpdir.mkdir("release-scripts-test2").join("release.env")
    file2.write("bogus line that will fail")
    try:
        bindings = read_env_file(file2.realpath())
        assert "This should not be successful" != ""
    except EnvFileSyntaxError as e:
        assert (
            str(e)
            == "unable to parse the environment line (line: 1) 'bogus line that will fail'"
        )


@pytest.mark.parametrize(
    ("message", "expected"),
    [
        pytest.param("", "", id="empty_string"),
        pytest.param("single line", "single line", id="single_line"),
        pytest.param("Merge pull request rstudio/test", "PR test", id="abbreviation"),
        pytest.param("line one\nline two", "line one", id="multi_line"),
    ],
)
def test_abbrev_message(message, expected):
    assert abbrev_message(message) == expected


@pytest.mark.parametrize(
    ("sha", "expected"),
    [
        pytest.param("", "", id="empty_string"),
        pytest.param("123", "123", id="less_than_seven"),
        pytest.param("1234567", "1234567", id="equals_seven"),
        pytest.param("123456789", "1234567", id="more_than_seven"),
    ],
)
def test_abbrev_sha(sha, expected):
    assert abbrev_sha(sha) == expected


# OUTPUT WRITER


@pytest.mark.parametrize(
    ("step_num", "msg", "expected"),
    [
        pytest.param(1, "", "[1]   ...", id="empty_string"),
        pytest.param(1, "test message", "[1]   test message...", id="base_case"),
        pytest.param(
            10, "test message", "[10]  test message...", id="multi_digit_alignment"
        ),
    ],
)
def test_output_writer_begin(step_num, msg, expected):

    mock_print = create_autospec(print)
    output_writer = OutputWriter(print_fn=mock_print)

    output_writer.begin(step_num, msg)
    mock_print.assert_called_once_with(expected, end="", flush=True)
    assert output_writer.position == len(expected)


@pytest.mark.parametrize(
    ("starting_pos", "new_pos", "expected"),
    [
        pytest.param(0, 5, "     ", id="zero_start"),
        pytest.param(3, 5, "  ", id="non_zero_start"),
    ],
)
def test_output_writer_fill_to(starting_pos, new_pos, expected):

    mock_print = create_autospec(print)
    output_writer = OutputWriter(print_fn=mock_print)
    output_writer.position = starting_pos

    output_writer.fill_to(new_pos)
    mock_print.assert_called_once_with(expected, end="", flush=True)
    assert output_writer.position == new_pos


def test_output_writer_busy_feedback():

    mock_print = create_autospec(print)
    output_writer = OutputWriter(print_fn=mock_print)

    output_writer.busy_feedback()
    assert output_writer.position == 1
    mock_print.assert_called_with(".", end="", flush=True)

    output_writer.busy_feedback()
    assert output_writer.position == 2
    mock_print.assert_called_with(".", end="", flush=True)

    output_writer.busy_feedback("x")
    assert output_writer.position == 3
    mock_print.assert_called_with("x", end="", flush=True)


@pytest.mark.parametrize(
    ("msg", "expected"),
    [
        pytest.param("", "[OK]   ", id="empty_string"),
        pytest.param("test message", "[OK]   test message", id="base_case"),
    ],
)
def test_output_writer_success(msg, expected):

    mock_print = create_autospec(print)
    output_writer = OutputWriter(print_fn=mock_print)

    output_writer.success(msg)

    mock_print.assert_any_call(" " * output_writer.label_width, end="", flush=True)
    mock_print.assert_called_with(expected, flush=True)
    assert output_writer.position == 0


@pytest.mark.parametrize(
    ("msg"),
    [
        pytest.param("", id="empty_string"),
        pytest.param("test message", id="base_case"),
    ],
)
def test_output_writer_log_zero_starting_pos(msg):

    mock_print = create_autospec(print)
    output_writer = OutputWriter(print_fn=mock_print)

    output_writer.log(msg)

    mock_print.assert_called_with(msg, flush=True)


@pytest.mark.parametrize(
    ("msg"),
    [
        pytest.param("", id="empty_string"),
        pytest.param("test message", id="base_case"),
    ],
)
def test_output_writer_log_non_zero_starting_pos(msg):

    mock_print = create_autospec(print)
    output_writer = OutputWriter(print_fn=mock_print)
    output_writer.position = 1

    output_writer.log(msg)

    assert output_writer.position == 0
    mock_print.assert_called_with(msg, flush=True)


@pytest.mark.parametrize(
    ("msg"),
    [
        pytest.param("", id="empty_string"),
        pytest.param("test message", id="base_case"),
    ],
)
def test_output_writer_failure_no_exception(msg):

    mock_print = create_autospec(print)
    output_writer = OutputWriter(print_fn=mock_print)

    with pytest.raises(SystemExit):
        output_writer.failure(msg)

    mock_print.assert_any_call(" " * output_writer.label_width, end="", flush=True)
    mock_print.assert_any_call("[ERROR]", flush=True)
    mock_print.assert_called_with(msg, flush=True)


def test_output_writer_failure_with_exception():

    mock_print = create_autospec(print)
    output_writer = OutputWriter(print_fn=mock_print)

    with pytest.raises(SystemExit):
        output_writer.failure("test message", IndexError)

    mock_print.assert_any_call(" " * output_writer.label_width, end="", flush=True)
    mock_print.assert_any_call("[ERROR]", flush=True)
    mock_print.assert_any_call(IndexError, flush=True)
    mock_print.assert_called_with("test message", flush=True)


@pytest.mark.skip(reason="not yet adapted for IDE/Workbench")
@responses.activate
def test_slack_notification_ok():

    slack_webhook = "https://mock.slack.webhook"

    responses.add(responses.POST, slack_webhook, body="ok", status=200)

    slack_notification(slack_webhook, "test message")
    responses.assert_call_count(slack_webhook, 1)


@pytest.mark.skip(reason="not yet adapted for IDE/Workbench")
@responses.activate
def test_slack_notification_ok_multi_channel():

    slack_webhook = "https://mock.slack.webhook"

    responses.add(responses.POST, slack_webhook, body="ok", status=200)

    slack_notification(
        slack_webhook, "test message", channels=["channel_a", "channel_b"]
    )
    responses.assert_call_count(slack_webhook, 2)


@responses.activate
def test_github_request():

    url = github_api_url("repo", "path")

    responses.add(responses.GET, url, json={"test": "result"}, status=200)

    actual_response = github_request("github_token", "repo", "path")

    assert actual_response == {"test": "result"}


@responses.activate
def test_github_request_no_json_in_response():
    url = github_api_url("repo", "path")

    responses.add(responses.GET, url, body="ok", status=200)

    actual_response = github_request("github_token", "repo", "path")

    assert actual_response == {}


@pytest.mark.skip(reason="not yet adapted for IDE/Workbench")
@responses.activate
def test_get_previous_public_release():

    response_text = """install_script:
  version: 2.0.0
rsc:
  full_version: 2000.01.1
  short_version: '2000.01'
    """

    responses.get(
        DOCS_VARIABLES_URL,
        body=response_text,
    )

    assert "2000.01.1" == get_previous_public_release("github_token")


# LOCAL REPO


def test_init_not_current():
    local_repo = LocalRepo("test/repo", "main")

    assert local_repo.repo == "test/repo"
    assert local_repo.main == "main"


def test_init_current():
    mock_run_command = create_autospec(run_command, return_value="expected_path    ")
    local_repo = LocalRepo(
        "test/repo", "main", run_command_fn=mock_run_command, current=True
    )

    assert local_repo.repo == "test/repo"
    assert local_repo.main == "main"

    mock_run_command.assert_called_once_with(
        cmd=["git", "rev-parse", "--show-toplevel"]
    )

    assert local_repo.path == "expected_path"

    assert local_repo.prev_dir is None


# **********************************
# Git Primitive Helpers
# **********************************


def test_clone_repo():
    output_writer = mock_output_writer()
    local_repo = LocalRepo("test/repo", "main")
    local_repo.clone = MagicMock()

    clone_repo(output_writer, 1, local_repo)

    output_writer.begin.assert_called_once_with(1, f"Cloning {local_repo.repo}")
    local_repo.clone.assert_called_once_with()
    output_writer.success.assert_called_once_with()


def test_checkout_new_branch():
    output_writer = mock_output_writer()

    local_repo = LocalRepo("test/repo", "main")
    local_repo.checkout_new_branch = MagicMock()

    branch_name = "branch"
    branch_commit = "12345"
    checkout_new_branch(output_writer, 1, local_repo, branch_name, branch_commit)

    output_writer.begin.assert_called_once_with(1, f"Creating branch {branch_name}")
    local_repo.checkout_new_branch.assert_called_once_with(branch_name, branch_commit)
    output_writer.success.assert_called_once_with()


def test_checkout_branch():
    output_writer = mock_output_writer()

    local_repo = LocalRepo("test/repo", "main")
    local_repo.checkout_branch = MagicMock()

    branch_name = "branch"
    checkout_branch(output_writer, 1, local_repo, branch_name)

    output_writer.begin.assert_called_once_with(1, f"Checking out branch {branch_name}")
    local_repo.checkout_branch.assert_called_once_with(branch_name)
    output_writer.success.assert_called_once_with()


def test_commit_branch():
    output_writer = mock_output_writer()

    local_repo = LocalRepo("test/repo", "main")
    local_repo.commit_files = MagicMock()

    commit_files = ["file_a", "file_b"]
    release = "2000.01.0"
    message = f"Bump IDE to version {release}"
    commit_branch(output_writer, 1, local_repo, commit_files, release)

    output_writer.begin.assert_called_once_with(1, f"Committing {local_repo.repo}")
    local_repo.commit_files.assert_called_once_with(commit_files, message)
    output_writer.success.assert_called_once_with()


def test_push_branch():
    output_writer = mock_output_writer()

    local_repo = LocalRepo("test/repo", "main")
    local_repo.push_current_branch = MagicMock()

    push_branch(output_writer, 1, local_repo)

    output_writer.begin.assert_called_once_with(1, f"Pushing {local_repo.repo}")
    local_repo.push_current_branch.assert_called_once_with()
    output_writer.success.assert_called_once_with()


def test_open_pr():
    output_writer = mock_output_writer()

    local_repo = LocalRepo("test/repo", "main")
    test_url = "test/url"
    local_repo.open_pull_request = MagicMock(return_value={"html_url": test_url})

    release = "2000.01.0"
    title = f"Bump IDE to version {release}"
    open_pr(output_writer, 1, local_repo, release)

    output_writer.begin.assert_called_once_with(1, f"Opening PR for {local_repo.repo}")
    local_repo.open_pull_request.assert_called_once_with(title, None)
    output_writer.success.assert_called_once_with(test_url)


def test_local_repo_clone():
    mock_run_command = create_autospec(run_command)
    local_repo = LocalRepo("test/repo", "main", run_command_fn=mock_run_command)
    local_repo.clone()
    mock_run_command.assert_called_once_with(
        cmd=["git", "clone", "--filter=tree:0", "git@github.com:test/repo.git"],
        cwd=local_repo.tempdir,
    )


def test_local_repo_get_origin():
    mock_run_command = create_autospec(run_command, return_value="expected_origin     ")
    local_repo = LocalRepo("test/repo", "main", run_command_fn=mock_run_command)
    actual_origin = local_repo.get_origin()

    mock_run_command.assert_called_once_with(
        cmd=["git", "remote", "get-url", "origin"], cwd=local_repo.path
    )
    assert actual_origin == "expected_origin"



def test_local_repo_get_commit():
    mock_run_command = create_autospec(run_command, return_value="expected_commit     ")
    local_repo = LocalRepo("test/repo", "main", run_command_fn=mock_run_command)
    actual_commit = local_repo.get_commit("test_ref")

    mock_run_command.assert_called_once_with(
        cmd=["git", "rev-parse", "test_ref"], cwd=local_repo.path
    )
    assert actual_commit == "expected_commit"


def test_local_repo_fetch():
    mock_run_command = create_autospec(run_command)
    local_repo = LocalRepo("test/repo", "main", run_command_fn=mock_run_command)
    local_repo.fetch()

    mock_run_command.assert_called_once_with(
        cmd=["git", "fetch", "origin", "--tags", "main"], cwd=local_repo.path
    )


def test_local_repo_has_tag():
    mock_run_command = create_autospec(run_command, return_value="expected_tag")
    local_repo = LocalRepo("test/repo", "main", run_command_fn=mock_run_command)
    has_tag = local_repo.has_tag("expected_tag")

    mock_run_command.assert_called_once_with(
        cmd=["git", "tag", "--list", "expected_tag"], cwd=local_repo.path
    )
    assert has_tag


def test_local_repo_does_not_have_tag():
    mock_run_command = create_autospec(run_command, return_value="")
    local_repo = LocalRepo("test/repo", "main", run_command_fn=mock_run_command)
    has_tag = local_repo.has_tag("expected_tag")

    mock_run_command.assert_called_once_with(
        cmd=["git", "tag", "--list", "expected_tag"], cwd=local_repo.path
    )
    assert not has_tag


@pytest.mark.skip(reason="not yet adapted for IDE/Workbench")
def test_local_repo_create_tag():
    mock_run_command = create_autospec(run_command)
    local_repo = LocalRepo("test/repo", "main", run_command_fn=mock_run_command)
    local_repo.create_tag("tag_name", "commit", "message")

    mock_run_command.assert_called_once_with(
        cmd=["git", "tag", "-a", "-m", "message", "tag_name", "commit"],
        cwd=local_repo.path,
    )


def test_local_repo_push_current_branch():
    mock_run_command = create_autospec(run_command)
    local_repo = LocalRepo("test/repo", "main", run_command_fn=mock_run_command)
    local_repo.push_current_branch()

    mock_run_command.assert_called_once_with(
        cmd=["git", "push", "--no-verify", "-u", "origin", "HEAD"], cwd=local_repo.path
    )


def test_local_repo_push_tags():
    mock_run_command = create_autospec(run_command)
    local_repo = LocalRepo("test/repo", "main", run_command_fn=mock_run_command)
    local_repo.push_tags()

    mock_run_command.assert_called_once_with(
        cmd=["git", "push", "--no-verify", "-u", "origin", "--tags"],
        cwd=local_repo.path,
    )


def test_local_repo_get_current_branch():
    mock_run_command = create_autospec(run_command)
    local_repo = LocalRepo("test/repo", "main", run_command_fn=mock_run_command)
    local_repo.get_current_branch()

    mock_run_command.assert_called_once_with(
        cmd=["git", "rev-parse", "--abbrev-ref", "HEAD"], cwd=local_repo.path
    )


def test_local_repo_revert_files():
    files = ["file_a", "file_b"]

    mock_run_command = create_autospec(run_command)
    local_repo = LocalRepo("test/repo", "main", run_command_fn=mock_run_command)
    local_repo.revert_files(files)

    mock_run_command.assert_called_once_with(
        cmd=["git", "checkout", "--"] + files, cwd=local_repo.path
    )


def test_local_repo_checkout_new_branch():
    mock_run_command = create_autospec(run_command)
    local_repo = LocalRepo("test/repo", "main", run_command_fn=mock_run_command)
    local_repo.checkout_new_branch("branch_name", "here")

    mock_run_command.assert_any_call(cmd=["git", "reset", "HEAD"], cwd=local_repo.path)
    mock_run_command.assert_any_call(cmd=["git", "stash"], cwd=local_repo.path)
    mock_run_command.assert_called_with(
        cmd=["git", "checkout", "-B", "branch_name", "here"], cwd=local_repo.path
    )


def test_local_repo_commit_files_single():
    mock_run_command = create_autospec(run_command)
    local_repo = LocalRepo("test/repo", "main", run_command_fn=mock_run_command)
    local_repo.commit_files("file_a", "message")

    mock_run_command.assert_any_call(cmd=["git", "add", "file_a"], cwd=local_repo.path)
    mock_run_command.assert_called_with(
        cmd=["git", "commit", "--no-verify", "-m", "message"], cwd=local_repo.path
    )


def test_local_repo_commit_files_multi():
    mock_run_command = create_autospec(run_command)
    local_repo = LocalRepo("test/repo", "main", run_command_fn=mock_run_command)
    local_repo.commit_files(["file_a", "file_b"], "message")

    mock_run_command.assert_any_call(
        cmd=["git", "add", "file_a", "file_b"], cwd=local_repo.path
    )
    mock_run_command.assert_called_with(
        cmd=["git", "commit", "--no-verify", "-m", "message"], cwd=local_repo.path
    )
