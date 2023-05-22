#!/usr/bin/env python3


# This script implements an integration test of the build workflow expressed in build_release.py.
# It runs against the mock repo located at:
# https://github.com/rstudio/rsc-release-testbed.
#
# The build integration test runs through three primary "groups" of commands:
#
# [1] Preamble steps set up the testbed to mimic the expected state of the "real" connect repository.
#      For example, the preamble sets up expected milestones for the build workflow to close.
# [2] The script runs a subset of the real build workflow against the testbed. It currently focuses on
#      Github operations which are easily verifiable. It also injects PR verification steps and auto-merges the PRs
#      if they pass verification.
# [3] Cleanup steps return the repo to a clean state for the next integration test run by, for example,
#      deleting newly created milestones and tags.
#
# See the README for usage details

import argparse
from requests import HTTPError
from datetime import date

from release_common import (
    LocalRepo,
    read_env_github_token,
    read_env_jenkins_token,
    read_env_jenkins_username,
    read_env_slack_webhook,
    get_next_hotpatch_release,
    get_next_release,
    github_request,
    clone_repo,
    merge_pr,
    get_raw_file_contents,
    get_raw_file_url,
    get_previous_public_release,
    get_head_commit,
    is_hotpatch,
)

from build_release import (
    NEWS_FILE,
    NEWS_CLOUD_FILE,
    BUILD_PREP_STEPS,
    MILESTONE_STEPS,
    NEWS_TAGS_STEPS,
    run,
    _release_prep_branch,
)

from test_helpers import read_testdata_file


TEST_CONNECT_REPO = LocalRepo("", "main")


def get_milestone_number_for_name(
    output_writer, env_github_token, connect_repo, milestone_name
):
    try:
        result = github_request(
            env_github_token, connect_repo.repo, "/milestones?state=all", method="GET"
        )

        for milestone in result:
            if milestone["title"] == milestone_name:
                return milestone["number"]

        output_writer.failure(
            f"Unable to find number for milestone with name {milestone_name}"
        )

    except Exception as exc:
        output_writer.failure(
            f"Error getting number for milestone {milestone_name}", exc
        )


def preamble_clone_connect_repo(output_writer, step_num, connect_repo, **kw):
    clone_repo(output_writer, step_num, connect_repo)


def preamble_check_current_milestone_exists(
    output_writer, step_num, env_github_token, connect_repo, release, **kw
):
    milestone_name = "v" + release
    output_writer.begin(
        step_num, "[Preamble] checking to see if milestone already exists"
    )

    # check to see if milestone already exists, and in the closed state
    try:
        results = github_request(
            env_github_token,
            connect_repo.repo,
            "/milestones?state=closed",
            method="GET",
        )
    except Exception as e:
        output_writer.failure(
            f"Error encountered communicating with the Github API - [{e}]"
        )

    # parse the response from the previous GET request into a list
    closed_milestones = [elem["title"] for elem in results]

    # if the current_milestone exists on the API side and it is in a closed state then fail out of the scripts.
    if milestone_name in closed_milestones:
        output_writer.failure(
            f"Milestone [{milestone_name}] is closed and already exists. Please remove milestone manually before continuing."
        )

    output_writer.success()


def preamble_open_current_milestone(
    output_writer, step_num, env_github_token, connect_repo, release, **kw
):

    milestone_name = "v" + release

    output_writer.begin(step_num, f"[Preamble] opening milestone {milestone_name}")
    try:
        data = dict(title=milestone_name)
        result = github_request(
            env_github_token,
            connect_repo.repo,
            "/milestones?state=open",
            method="POST",
            data=data,
        )
        output_writer.success(
            "Milestone {id}: {url}".format(id=result["number"], url=result["html_url"])
        )
    except HTTPError as http_err:
        if http_err.response.status_code == 422:
            output_writer.success(
                f"Milestone [{milestone_name}] already exists and is open. Continuing..."
            )
        else:
            output_writer.failure(
                f"Received [{http_err.response.status_code}] from github API - [{http_err}]"
            )
    except Exception as exc:
        output_writer.failure(f"Error creating milestone {milestone_name}", exc)


def cleanup_delete_tag(output_writer, step_num, connect_repo, tagname, **kw):
    """Deletes the provided tag from the test repo"""
    output_writer.begin(step_num, f"[Cleanup] deleting tag {tagname}")
    connect_repo.delete_tag(tagname)
    output_writer.success()


def cleanup_delete_milestone(
    output_writer, step_num, env_github_token, connect_repo, milestone_name
):
    """Deletes the provided milestone from the test repo"""
    output_writer.begin(step_num, f"[Cleanup] deleting milestone {milestone_name}")
    try:
        milestone_number = get_milestone_number_for_name(
            output_writer, env_github_token, connect_repo, milestone_name
        )
        github_request(
            env_github_token,
            connect_repo.repo,
            f"/milestones/{milestone_number}",
            method="DELETE",
        )
        output_writer.success()
    except Exception as exc:
        output_writer.failure(f"Error creating milestone {milestone_name}", exc)


def cleanup_delete_current_milestone(
    output_writer, step_num, env_github_token, connect_repo, release, **kw
):
    """Deletes the current milestone to return the testbed to its original state"""
    milestone_name = "v" + release
    cleanup_delete_milestone(
        output_writer, step_num, env_github_token, connect_repo, milestone_name
    )


def cleanup_delete_next_milestone(
    output_writer, step_num, env_github_token, connect_repo, release, **kw
):
    """Deletes the next release's milestone to return the testbed to its original state"""
    if is_hotpatch(release):
        return

    milestone_name = "v" + get_next_release(release)
    cleanup_delete_milestone(
        output_writer, step_num, env_github_token, connect_repo, milestone_name
    )


def merge_connect_repo(
    output_writer, step_num, connect_repo, release, skip_pr_automerge, **kw
):
    """Auto-merges the connect repo after verification of PR contents"""
    merge_pr(
        output_writer,
        step_num,
        connect_repo,
        _release_prep_branch(release),
        skip_pr_automerge,
    )


def verify_news_updates(
    output_writer, step_num, env_github_token, connect_repo, release, **kw
):
    """Verifies that the expected NEWS_FILE update is represented in the PR"""
    output_writer.begin(step_num, f"Verifying updates to {NEWS_FILE}")

    today = date.today().strftime("%B %d, %Y")

    expected_news_template = read_testdata_file(
        "integration/build/expected_news_template.md"
    )

    expected = expected_news_template.format(release=release, today=today)

    pr_contents = get_raw_file_contents(
        env_github_token,
        get_raw_file_url(connect_repo, _release_prep_branch(release), NEWS_FILE),
    )

    assert expected in pr_contents
    output_writer.success()


def verify_news_cloud_updates(
    output_writer, step_num, env_github_token, connect_repo, release, **kw
):
    """Verifies that the expected NEWS_CLOUD_FILE update is represented in the PR"""
    output_writer.begin(step_num, f"Verifying updates to {NEWS_CLOUD_FILE}")

    today = date.today().strftime("%B %d, %Y")

    expected_news_cloud_template = read_testdata_file(
        "integration/build/expected_news_cloud_template.md"
    )

    expected = expected_news_cloud_template.format(release=release, today=today)

    pr_contents = get_raw_file_contents(
        env_github_token,
        get_raw_file_url(connect_repo, _release_prep_branch(release), NEWS_CLOUD_FILE),
    )

    assert expected in pr_contents
    output_writer.success()


# Run before integration test to set up the expected initial state
PREAMBLE_STEPS = [
    preamble_check_current_milestone_exists,
    preamble_open_current_milestone,
    preamble_clone_connect_repo,
]

# Run after integration test to return to expected initial state
CLEANUP_STEPS = [
    cleanup_delete_tag,
    cleanup_delete_current_milestone,
    cleanup_delete_next_milestone,
]

# Runs testable steps e2e against the test repo, with verification and
# auto-merge steps injected into the workflow
INTEGRATION_TEST_STEPS = (
    PREAMBLE_STEPS
    + BUILD_PREP_STEPS
    + MILESTONE_STEPS
    + NEWS_TAGS_STEPS
    + [verify_news_updates, verify_news_cloud_updates, merge_connect_repo]
    + CLEANUP_STEPS
)


PROGRAM_HELP = """
Use this script to run build-release integration tests against the rsc-release-testbed repo.
"""


def parse_args():

    parser = argparse.ArgumentParser(
        description="Integration testing for build_release.py",
        epilog=PROGRAM_HELP,
        formatter_class=argparse.RawDescriptionHelpFormatter,
    )

    parser.add_argument(
        "--step",
        type=int,
        choices=range(0, len(INTEGRATION_TEST_STEPS)),
        default=0,
        help="Resume at the specified step.",
        metavar="STEP",
    )

    group = parser.add_mutually_exclusive_group(required=True)
    group.add_argument(
        "--monthly",
        action="store_true",
        help="Run integration tests against next monthly release",
    )
    group.add_argument(
        "--hotpatch",
        action="store_true",
        help="Run integration tests against next hotpatch release",
    )

    args = parser.parse_args()

    return args


def run_integration_test():
    args = parse_args()

    args.connect_repo = TEST_CONNECT_REPO

    print("REPO")
    print("\tconnect: " + str(args.connect_repo))

    previous_release = get_previous_public_release(read_env_github_token())
    release = get_next_release(previous_release)
    if args.hotpatch:
        release = get_next_hotpatch_release(previous_release)

    print(f"Previous public release: {previous_release}")
    print(f"Release under test: {release}")
    print()

    args.release = release
    args.tagname = "v" + release

    args.env_github_token = read_env_github_token()
    args.env_jenkins_username = read_env_jenkins_username()
    args.env_jenkins_token = read_env_jenkins_token()
    args.env_slack_webhook = read_env_slack_webhook()

    args.commit = get_head_commit(TEST_CONNECT_REPO)

    # Not regularly useful enough to bake into the command-line function,
    # but this flag stops the PR automerge for debugging purposes
    args.skip_pr_automerge = False  # placeholder

    run(INTEGRATION_TEST_STEPS, args)


if __name__ == "__main__":
    run_integration_test()
