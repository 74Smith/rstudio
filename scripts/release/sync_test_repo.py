#!/usr/bin/env python3

import argparse

from build_release import CONNECT_REPO, NEWS_FILES
from publish_release import (
    DASH_COM_FILES,
    DOCS_FILES,
    RSTUDIO_DASH_COM_REPO,
    RSTUDIO_DOCS_REPO,
)
from release_common import (
    LocalRepo,
    OutputWriter,
    clone_repo,
    commit_branch,
    read_env_github_token,
    get_previous_public_release,
    get_raw_file_contents,
    get_raw_file_url,
    push_branch,
)

TEST_REPO_NAME = "rstudio/rsc-release-testbed"
TEST_REPO_MAIN = "main"
TEST_DOCS_REPO = LocalRepo(TEST_REPO_NAME, TEST_REPO_MAIN)
TEST_DASH_COM_REPO = LocalRepo(TEST_REPO_NAME, TEST_REPO_MAIN)
TEST_CONNECT_REPO = LocalRepo(TEST_REPO_NAME, TEST_REPO_MAIN)


def is_file_changed(output_writer, repo, file_path, contents):
    try:
        target_filename = repo.file_path(file_path)
        with open(target_filename, "r") as f:
            target_contents = f.read()

        return contents != target_contents

    except Exception as exc:
        output_writer.failure(f"Error analyzing {file_path}", exc)


def copy_file_contents(output_writer, repo, file_path, contents):
    try:
        target_filename = repo.file_path(file_path)
        with open(target_filename, "w") as f:
            f.write(contents)

    except Exception as exc:
        output_writer.failure(f"Error copying {file_path}", exc)


def sync_repo(output_writer, step_num, source_repo, test_repo, release, files):

    clone_repo(output_writer, step_num, test_repo)

    any_file_modified = False
    for file in files:
        raw_file_url = get_raw_file_url(source_repo, source_repo.main, file)
        contents = get_raw_file_contents(read_env_github_token(), raw_file_url)
        if is_file_changed(output_writer, test_repo, file, contents):
            any_file_modified = True
            copy_file_contents(output_writer, test_repo, file, contents)

    if not any_file_modified:
        output_writer.success("No files changed, nothing to commit")
        return

    prefixed_release = f"SYNC_{release}"
    commit_branch(output_writer, step_num, test_repo, files, prefixed_release)
    push_branch(output_writer, step_num, test_repo)


def sync_docs_repo(
    output_writer, step_num, rstudio_docs_repo, test_rstudio_docs_repo, release, **kw
):
    sync_repo(
        output_writer,
        step_num,
        rstudio_docs_repo,
        test_rstudio_docs_repo,
        release,
        DOCS_FILES,
    )


def sync_dash_com_repo(
    output_writer,
    step_num,
    rstudio_dash_com_repo,
    test_rstudio_dash_com_repo,
    release,
    **kw,
):
    sync_repo(
        output_writer,
        step_num,
        rstudio_dash_com_repo,
        test_rstudio_dash_com_repo,
        release,
        DASH_COM_FILES,
    )


def sync_connect_repo(
    output_writer, step_num, connect_repo, test_connect_repo, release, **kw
):
    sync_repo(
        output_writer, step_num, connect_repo, test_connect_repo, release, NEWS_FILES
    )


PUBLISH_STEPS = [
    sync_docs_repo,
    sync_dash_com_repo,
]

BUILD_STEPS = [sync_connect_repo]

PROGRAM_HELP = """
Use this script to sync the testbed to the files in the main repos
"""


def parse_args():

    parser = argparse.ArgumentParser(
        description="Testbed sync",
        epilog=PROGRAM_HELP,
        formatter_class=argparse.RawDescriptionHelpFormatter,
    )

    group = parser.add_mutually_exclusive_group(required=True)
    group.add_argument("--build", action="store_true", help="Run sync for build files")
    group.add_argument(
        "--publish", action="store_true", help="Run sync for publish files"
    )

    args = parser.parse_args()

    return args


def run_publish_sync(args):

    args.release = get_previous_public_release(read_env_github_token())

    args.rstudio_docs_repo = RSTUDIO_DOCS_REPO
    args.rstudio_dash_com_repo = RSTUDIO_DASH_COM_REPO

    args.test_rstudio_docs_repo = TEST_DOCS_REPO
    args.test_rstudio_dash_com_repo = TEST_DASH_COM_REPO

    print("Syncing publish source repos with testbed...")
    print("source repos:")
    print("\tdocs: " + str(args.rstudio_docs_repo))
    print("\trstudio-com: " + str(args.rstudio_dash_com_repo))
    print("test repos:")
    print("\tdocs: " + str(args.test_rstudio_docs_repo))
    print("\trstudio-com: " + str(args.test_rstudio_dash_com_repo))
    print()

    output_writer = OutputWriter()

    for i in range(0, len(PUBLISH_STEPS)):
        PUBLISH_STEPS[i](output_writer, i, **(args.__dict__), args=args)

    print("Finished testbed sync.")


def run_build_sync(args):

    args.release = get_previous_public_release(read_env_github_token())

    args.connect_repo = CONNECT_REPO
    args.test_connect_repo = TEST_CONNECT_REPO

    print("Syncing connect repo with testbed...")
    print("source repos:")
    print("\tconnect: " + str(args.connect_repo))
    print("test repos:")
    print("\tconnect: " + str(args.test_connect_repo))
    print()

    output_writer = OutputWriter()

    for i in range(0, len(BUILD_STEPS)):
        BUILD_STEPS[i](output_writer, i, **(args.__dict__), args=args)

    print("Finished testbed sync.")


if __name__ == "__main__":
    args = parse_args()

    if args.publish:
        run_publish_sync(args)

    if args.build:
        run_build_sync(args)

    print("Done.")
