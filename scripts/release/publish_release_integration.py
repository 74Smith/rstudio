#!/usr/bin/env python3

# This script implements an integration test of the publication workflow expressed in publish_release.py.
# It runs against the mock repo located at:
# https://github.com/rstudio/rsc-release-testbed.
#
#
# This script currently focuses on Github operations which are easily verifiable. Specifically, it focuses on testing
# expected github operations against:
#
# https://github.com/rstudio/docs.rstudio.com
# https://github.com/rstudio/rstudio-com
#
# For each PR against the above repositories, it injects PR verification steps and auto-merges the PRs if they pass verification.
#
# See the README for usage details.


import argparse
import yaml

from release_common import (
    LocalRepo,
    read_env_github_token,
    get_next_hotpatch_release,
    get_next_release,
    get_raw_file_url,
    get_raw_file_contents,
    merge_pr,
    short_version,
    get_previous_public_release,
)

from publish_release import (
    DASH_COM_BUILDS_PATH,
    DOCS_DOCUMENTATION_PATH,
    PREVIOUS_VERSIONS_TEMPLATE,
    RSTUDIO_DOCS_STEPS,
    RSTUDIO_DASH_COM_STEPS,
    DOCS_VARS_CONNECT_PATH,
    get_docs_branch_name,
    get_rstudio_dash_com_branch_name,
    run_publish,
)

# The same repo is reused for multiple test PRs
TEST_REPO_NAME = ""
TEST_DOCS_REPO = LocalRepo(TEST_REPO_NAME, "main")
TEST_DASH_COM_REPO = LocalRepo(TEST_REPO_NAME, "main")


def merge_docs_repo(
    output_writer, step_num, rstudio_docs_repo, release, skip_pr_automerge, **kw
):
    """Auto-merges changes to the test docs repo"""
    merge_pr(
        output_writer,
        step_num,
        rstudio_docs_repo,
        get_docs_branch_name(release),
        skip_pr_automerge,
    )


def merge_dash_com_repo(
    output_writer, step_num, rstudio_dash_com_repo, release, skip_pr_automerge, **kw
):
    """Auto-merges changes to the test rstudio-com repo"""
    merge_pr(
        output_writer,
        step_num,
        rstudio_dash_com_repo,
        get_rstudio_dash_com_branch_name(release),
        skip_pr_automerge,
    )


def verify_docs_vars_connect(
    output_writer, step_num, env_github_token, rstudio_docs_repo, release, **kw
):
    """Verifies that the docs variables file is updated correctly."""

    output_writer.begin(step_num, f"Verifying {DOCS_VARS_CONNECT_PATH}")

    pr_contents = get_raw_file_contents(
        env_github_token,
        get_raw_file_url(
            rstudio_docs_repo, get_docs_branch_name(release), DOCS_VARS_CONNECT_PATH
        ),
    )
    pr_contents_yaml = yaml.safe_load(pr_contents)

    assert release == pr_contents_yaml["rsc"]["full_version"]
    assert short_version(release) == pr_contents_yaml["rsc"]["short_version"]

    output_writer.success()


def verify_docs_documentation(
    output_writer, step_num, env_github_token, rstudio_docs_repo, release, **kw
):
    """Verifies that the docs documentation file is updated correctly."""

    output_writer.begin(step_num, f"Verifying {DOCS_DOCUMENTATION_PATH}")

    pr_contents = get_raw_file_contents(
        env_github_token,
        get_raw_file_url(
            rstudio_docs_repo,
            get_docs_branch_name(release),
            DOCS_DOCUMENTATION_PATH,
        ),
    )

    expected_content = (
        '--8<-- "previous-versions/snippets/unsupported.md"\n'
        + PREVIOUS_VERSIONS_TEMPLATE.format(
            release=release,
            short_release=short_version(release),
        )
    )

    assert expected_content in pr_contents

    output_writer.success()


def verify_dash_com_builds(
    output_writer, step_num, env_github_token, rstudio_dash_com_repo, release, **kw
):
    """Verifies that the dash com builds file is updated correctly."""

    output_writer.begin(step_num, f"Verifying {DASH_COM_BUILDS_PATH}")

    pr_contents = get_raw_file_contents(
        env_github_token,
        get_raw_file_url(
            rstudio_dash_com_repo,
            get_rstudio_dash_com_branch_name(release),
            DASH_COM_BUILDS_PATH,
        ),
    )
    pr_contents_yaml = yaml.safe_load(pr_contents)

    assert release == pr_contents_yaml["connect"]

    output_writer.success()


# Inject verification and auto-merge steps into publication github flow
GITHUB_INTEGRATION_STEPS = (
    RSTUDIO_DOCS_STEPS
    + [verify_docs_vars_connect, verify_docs_documentation, merge_docs_repo]
    + RSTUDIO_DASH_COM_STEPS
    + [verify_dash_com_builds, merge_dash_com_repo]
)


PROGRAM_HELP = """
Use this script to run publish-release integration tests against the rsc-release-testbed repo.
"""


def parse_args():
    parser = argparse.ArgumentParser(
        description="Integration testing for publish_release.py",
        epilog=PROGRAM_HELP,
        formatter_class=argparse.RawDescriptionHelpFormatter,
    )

    parser.add_argument(
        "--step",
        type=int,
        choices=range(0, len(GITHUB_INTEGRATION_STEPS)),
        default=0,
        help="Resume at the specified step.",
        metavar="STEP",
    )

    parser.add_argument(
        "--skip-pr-automerge",
        action="store_true",
        help="Skip automerging PRs / old branch cleanup (useful for debugging)",
        default=False,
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

    args.rstudio_docs_repo = TEST_DOCS_REPO
    args.rstudio_dash_com_repo = TEST_DASH_COM_REPO

    print("REPOS")
    print("\tdocs: " + str(args.rstudio_docs_repo))
    print("\trstudio-com: " + str(args.rstudio_dash_com_repo))
    print()

    previous_release = get_previous_public_release(read_env_github_token())
    release = get_next_release(previous_release)
    if args.hotpatch:
        release = get_next_hotpatch_release(previous_release)

    print(f"Previous public release: {previous_release}")
    print(f"Release under test: {release}")
    print()

    args.release = release
    args.tagname = "v" + release
    args.message = f"Bump Connect to version {args.release}"

    args.env_github_token = read_env_github_token()

    if args.skip_pr_automerge:
        print("Skipping PR automerges.")

    print(f"Running integration test for release: {args.release}")
    run_publish(GITHUB_INTEGRATION_STEPS, args)
    print("Done.")


if __name__ == "__main__":
    run_integration_test()
