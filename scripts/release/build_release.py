#!/usr/bin/env python3
import argparse
import os
import os.path
import sys
import time

from release_common import (
    github_html_url,
    github_request,
    numstring_boolean,
    get_github_action_run_for_commit,
    run_github_actions_workflow,
    slack_notification,
    abbrev_sha,
    release_number,
    is_hotpatch,
    get_next_release,
    push_branch,
    checkout_branch,
    commit_branch,
    open_pr,
    read_env_jenkins_token,
    read_env_jenkins_username,
    read_env_github_token,
    read_env_slack_webhook,
    LocalRepo,
    OutputWriter,
    CONNECT_REPO_NAME,
    CONNECT_BOTS_CHANNEL,
    CONNECT_CHANNEL,
)

from latest_news import get_latest_news
from update_news_headers import update_news_headers
from unreleased_news_headers import unreleased_news_headers

MAIN = "main"
CI_WORKFLOW_NAME = "ci"

BLOCKING_ISSUES_PATH = "/issues?state=open&labels=blocking"


CONNECT_REPO = LocalRepo(CONNECT_REPO_NAME, MAIN, current=True)

CI_POLL_INTERVAL = 10
NEWS_FILE = "NEWS.md"
NEWS_CLOUD_FILE = "NEWS.cloud.md"
NEWS_FILES = [NEWS_FILE, NEWS_CLOUD_FILE]
NEWS_FILE_KEYWORDS = ["### Breaking", "### New", "### Fixed", "### Deprecated"]


# **********************************
# PROCESS STEPS
# **********************************


def check_working_dir(output_writer, step_num, connect_repo, **kw):
    output_writer.begin(step_num, "Checking the working directory")
    repo_url = connect_repo.get_origin()
    repo_name = connect_repo.repo

    if repo_url.endswith(repo_name + ".git") or repo_url.endswith(repo_name):
        output_writer.success(os.getcwd())
    else:
        output_writer.failure(
            f"Your working directory does not appear to be a clone of {repo_name}"
        )


def check_blockers(output_writer, step_num, env_github_token, connect_repo, **kw):
    output_writer.begin(step_num, "Checking for blocking issues")
    try:
        result = github_request(
            env_github_token, connect_repo.repo, BLOCKING_ISSUES_PATH
        )
        if result == []:
            output_writer.success()
        else:
            issues = "\n".join(
                [
                    "{url}  {title}".format(url=issue["html_url"], title=issue["title"])
                    for issue in result
                ]
            )
            msg = "There are blocking issues. They must be fixed before releasing.\n"
            output_writer.failure(msg + issues)
    except Exception as exc:
        output_writer.failure("Error checking for blocking issues", exc)


def discover_commit_build(
    output_writer, step_num, env_github_token, connect_repo, commit, **kw
):
    output_writer.begin(
        step_num,
        "Discovering GitHub build on commit {commit}".format(commit=abbrev_sha(commit)),
    )

    run = get_github_action_run_for_commit(
        output_writer,
        env_github_token,
        connect_repo.repo,
        commit,
        CI_WORKFLOW_NAME,
        retries=1,
    )
    if run is None:
        output_writer.failure(f"Could not find a build for commit {commit} on {MAIN}")
        return

    output_writer.success(
        "Build {id}: {url}".format(
            id=run["run_number"],
            url=run["html_url"],
        )
    )


def wait_for_commit_build(
    output_writer, step_num, env_github_token, connect_repo, commit, **kw
):
    output_writer.begin(
        step_num,
        "Waiting for GitHub build on commit {commit}".format(commit=abbrev_sha(commit)),
    )

    run = get_github_action_run_for_commit(
        output_writer,
        env_github_token,
        connect_repo.repo,
        commit,
        CI_WORKFLOW_NAME,
        retries=1,
    )
    if run is None:
        output_writer.failure(f"Count not find a build for commit {commit} on {MAIN}")

    # poll for build completion
    while run["status"] != "completed":
        output_writer.busy_feedback()
        time.sleep(CI_POLL_INTERVAL)
        run = github_request(
            env_github_token,
            connect_repo.repo,
            "/actions/runs/{id}".format(id=run["id"]),
        )

    if run["conclusion"] == "success":
        output_writer.success(
            "Build {id}: {url}".format(
                id=run["run_number"],
                url=run["html_url"],
            )
        )
    else:
        # If the build is a failure, you need to fix that before proceeding.
        output_writer.failure(
            "Build {id} on commit {commit}: {status}. See details at {url}.".format(
                id=run["run_number"],
                commit=abbrev_sha(commit),
                status=run["conclusion"],
                url=run["html_url"],
            )
        )


def close_milestone(
    output_writer, step_num, env_github_token, connect_repo, release, **kw
):
    milestone_name = "v" + release
    output_writer.begin(step_num, f"Closing the release milestone {milestone_name}")
    try:
        result = github_request(
            env_github_token, connect_repo.repo, "/milestones?state=open"
        )

        for milestone in result:
            if milestone["title"] == milestone_name:
                path = "/milestones/{}".format(milestone["number"])
                data = dict(state="closed")
                result = github_request(
                    env_github_token, connect_repo.repo, path, method="POST", data=data
                )
                output_writer.success(
                    "Milestone {id}: {url}".format(
                        id=result["number"], url=result["html_url"]
                    )
                )
                return

        output_writer.failure(
            f"Could not find an open milestone named {milestone_name}"
        )
    except Exception as exc:
        output_writer.failure("Error closing milestone", exc)


def open_next_milestone(
    output_writer, step_num, env_github_token, connect_repo, release, **kw
):
    if is_hotpatch(release):
        return

    milestone_name = "v" + get_next_release(release)
    output_writer.begin(
        step_num, f"Opening the next release milestone {milestone_name}"
    )
    try:
        data = dict(title=milestone_name)
        result = github_request(
            env_github_token, connect_repo.repo, "/milestones", method="POST", data=data
        )
        output_writer.success(
            "Milestone {id}: {url}".format(id=result["number"], url=result["html_url"])
        )
    except Exception as exc:
        output_writer.failure(f"Error creating milestone {milestone_name}", exc)


def announce_release_build_start(
    output_writer, step_num, env_slack_webhook, connect_repo, release, commit, **kw
):
    output_writer.begin(step_num, "Announcing start of build on Slack")
    commit_url = connect_repo.get_commit_url(commit)

    msg = ":speech_balloon: Starting release build for {release} at <{commit_url}|{commit}>".format(
        release=release,
        commit_url=commit_url,
        commit=abbrev_sha(commit),
    )
    try:
        slack_notification(
            env_slack_webhook, msg, channels=[CONNECT_BOTS_CHANNEL, CONNECT_CHANNEL]
        )
        output_writer.success()
    except Exception as exc:
        output_writer.failure("Slack notification failed", exc)


def git_fetch(output_writer, step_num, connect_repo, **kw):
    output_writer.begin(step_num, "Fetching latest changes")
    connect_repo.fetch()
    output_writer.success()


def check_duplicate_tag(output_writer, step_num, connect_repo, tagname, **kw):
    output_writer.begin(step_num, f"Ensuring tag {tagname} is available")
    if connect_repo.has_tag(tagname):
        output_writer.failure(f"Tag {tagname} is already in use.")
    else:
        output_writer.success()


def check_news_not_empty(output_writer, step_num, **kw):
    output_writer.begin(step_num, "Checking for NEWS entries")
    news = get_latest_news(NEWS_FILE).strip().splitlines()
    if len(news) <= 2:
        # empty heading
        output_writer.failure("Unreleased NEWS section is empty")

    # Note: NEWS.cloud.md is not checked, as it is often empty and does not
    # trigger a failure.

    output_writer.success()


def tag_release(output_writer, step_num, connect_repo, tagname, **kw):
    output_writer.begin(step_num, f"Tagging release {tagname}")
    message = f"Release {tagname}"
    connect_repo.create_tag(tagname, "HEAD", message)
    output_writer.success()


def push_tag(output_writer, step_num, connect_repo, tagname, **kw):
    output_writer.begin(step_num, "Pushing the tag to github")
    connect_repo.push_tags()
    tag_url = github_html_url(connect_repo.repo, "releases/tag", tagname)
    output_writer.success(f"Tag {tagname}: {tag_url}")


def _release_prep_branch(release):
    return f"release-prep-{release}"


def checkout_release_branch(
    output_writer, step_num, connect_repo, release, commit, **kw
):
    branch_name = _release_prep_branch(release)
    checkout_branch(
        output_writer,
        step_num,
        connect_repo,
        branch_name,
        commit,
        begin_override=f"Checking out {branch_name} at {commit}",
    )


def set_news_headers(output_writer, step_num, connect_repo, release, **kw):
    output_writer.begin(step_num, f"Updating news for {release}")

    # make this step restartable in case of error
    connect_repo.revert_files(NEWS_FILES)

    try:
        update_news_headers(connect_repo, release)
        output_writer.success()
    except Exception as exc:
        output_writer.failure("Error updating NEWS", exc)


def commit_release_news_updates(output_writer, step_num, connect_repo, release, **kw):
    commit_branch(
        output_writer,
        step_num,
        connect_repo,
        NEWS_FILES,
        release,
        begin_override="Committing NEWS update",
        message_override=f"Add NEWS heading for {release}",
    )


def add_unreleased_to_news(output_writer, step_num, connect_repo, **kw):
    output_writer.begin(step_num, "Adding Unreleased section to NEWS")

    # make this step restartable in case of error
    connect_repo.revert_files(NEWS_FILES)

    try:
        unreleased_news_headers(connect_repo)
        output_writer.success()
    except Exception as exc:
        output_writer.failure("Error updating NEWS", exc)


def tidy_news_file(output_writer, step_num, connect_repo, **kw):
    _tidy_news_file(output_writer, step_num, connect_repo, NEWS_FILE)


def tidy_cloud_news_file(output_writer, step_num, connect_repo, **kw):
    _tidy_news_file(output_writer, step_num, connect_repo, NEWS_CLOUD_FILE)


def _tidy_news_file(output_writer, step_num, connect_repo, news_file):
    """
    This function combs through a NEWS.md or NEWS.cloud.md file and finds any XML comment opening and closing tags
    <!-- and -->
    and removes them from the markdown file
    """
    output_writer.begin(step_num, "Removing unused comment blocks from NEWS.md file")

    __open_tag = "<!--"
    __close_tag = "-->\n"

    news_file_path = os.path.join(connect_repo.path, news_file)
    news_file_content = None
    with open(news_file_path, mode="r") as reader:
        news_file_content = reader.read()
    readable_news_file_content = None
    found_stack = []

    # using a shrinking window on the string to find instances of <!-- ... -->
    # find all instances of <!--...--> and store then in found_stack
    while True:
        # create a copy of news_file_content for iterating over
        if readable_news_file_content is None:
            readable_news_file_content = news_file_content
        # find first instance of <!--
        start_index = readable_news_file_content.find(__open_tag)
        if start_index != -1:
            # every instance of <!-- must have an accompanying closing tag. find it
            end_index = readable_news_file_content.find(__close_tag)
            if end_index == -1:
                output_writer.failure(f"malformed {news_file} file")
                break
            found_stack.append(
                readable_news_file_content[start_index : end_index + len(__close_tag)]
            )
        else:
            # if we couldn't find a start index for __open_tag; we can assume we've reached the end of the document
            # or there is nothing left to do
            break

        # move the sliding window
        readable_news_file_content = readable_news_file_content[
            end_index + len(__close_tag) :
        ]

    # evaluate each elem in found_stack and determine if it's a candidate for removal
    # sometimes we get a string like <!-- https://github.com/golang/go/issues/47145 --> and we don't want to remove this!
    # if removal, then remove the substring from news_file_content
    while found_stack:
        s = found_stack.pop()
        if any(keyword in s for keyword in NEWS_FILE_KEYWORDS):
            # keyword found; replace entire string with a blank ""
            news_file_content = news_file_content.replace(s, "")

    with open(news_file_path, mode="w") as writer:
        writer.write(news_file_content)

    output_writer.success()


def commit_unreleased_news_updates(
    output_writer, step_num, connect_repo, release, **kw
):
    commit_branch(
        output_writer,
        step_num,
        connect_repo,
        NEWS_FILES,
        release,
        begin_override="Committing unreleased NEWS updates",
        message_override="Add unreleased NEWS heading",
    )


def push_release_branch(output_writer, step_num, connect_repo, **kw):
    push_branch(output_writer, step_num, connect_repo)


def open_release_pr(output_writer, step_num, connect_repo, release, **kw):
    open_pr(
        output_writer,
        step_num,
        connect_repo,
        release,
        title_override=f"Merge {release} release branch",
    )


def discover_tagged_build(
    output_writer, step_num, env_github_token, connect_repo, tagname, **kw
):
    output_writer.begin(step_num, f"Discovering GitHub build on tag {tagname}")

    # When building a tag, github puts the tag name in the `head_branch`
    # field, so specify `tagname` as the branch in our query.
    run = get_github_action_run_for_commit(
        output_writer, env_github_token, connect_repo.repo, tagname, CI_WORKFLOW_NAME
    )
    if run is None:
        output_writer.failure(f"Count not find a build for tag {tagname}")

    output_writer.success(
        "Build {id}: {url}".format(
            id=run["run_number"],
            url=run["html_url"],
        )
    )


def wait_for_tagged_build(
    output_writer, step_num, env_github_token, connect_repo, tagname, **kw
):
    output_writer.begin(step_num, f"Waiting for GitHub build on tag {tagname}")

    # When building a tag, github puts the tag name in the `head_branch`
    # field, so specify `tagname` as the branch in our query.
    run = get_github_action_run_for_commit(
        output_writer, env_github_token, connect_repo.repo, tagname, CI_WORKFLOW_NAME
    )
    if run is None:
        output_writer.failure(f"Count not find a build for tag {tagname}")

    while run["status"] != "completed":
        output_writer.busy_feedback()
        time.sleep(CI_POLL_INTERVAL)
        run = github_request(
            env_github_token,
            connect_repo.repo,
            "/actions/runs/{id}".format(id=run["id"]),
        )

    if run["conclusion"] == "success":
        output_writer.success(
            "Build {id}: {url}".format(
                id=run["run_number"],
                url=run["html_url"],
            )
        )
    else:
        # If the build is a failure, you need to fix that before proceeding.
        output_writer.failure(
            "Build {id} on tag {tagname}: {status}. See details at {url}.".format(
                id=run["run_number"],
                tagname=tagname,
                status=run["conclusion"],
                url=run["html_url"],
            )
        )


def wait_for_release_pull_request_to_merge(
    output_writer, step_num, connect_repo, release, past, **kw
):
    output_writer.begin(step_num, "Waiting for you to merge the release PR")
    if past:
        output_writer.success("(skipped)")
        return

    branch = _release_prep_branch(release)

    while True:
        pr = connect_repo.get_pull_request_for_branch(branch)
        if pr is None:
            output_writer.failure(
                f"Couldn't get PR for branch {branch} in {connect_repo.repo}"
            )

        if pr["state"] == "closed":
            break

        time.sleep(CI_POLL_INTERVAL)

    if pr.get("merged_at") is None:
        url = pr["html_url"]
        output_writer.failure(f"Pull request was closed without merging: {url}")
    else:
        output_writer.success()


def announce_release_build_complete(
    output_writer, step_num, env_slack_webhook, release, **kw
):
    output_writer.begin(step_num, "Announcing completion of release build on Slack")
    msg = f":white_check_mark: Release build for {release} is complete."
    try:
        slack_notification(
            env_slack_webhook, msg, channels=[CONNECT_BOTS_CHANNEL, CONNECT_CHANNEL]
        )
        output_writer.success()
    except Exception as exc:
        output_writer.failure("Slack notification failed", exc)


def deploy_to_bookdown(
    output_writer,
    step_num,
    env_github_token,
    connect_repo,
    release,
    tagname,
    past,
    dry_run=False,
    **kw,
):
    """
    See `.github/workflows/bookdown.yml`
    """
    output_writer.begin(step_num, "Deploying release build to bookdown servers")
    if past:
        output_writer.success("(skipped)")
        return

    inputs = {"version": release, "dry_run": numstring_boolean(dry_run)}
    run_github_actions_workflow(
        output_writer, env_github_token, connect_repo.repo, "bookdown", inputs, tagname
    )


BUILD_PREP_STEPS = [
    check_working_dir,
    check_blockers,
    git_fetch,
    check_duplicate_tag,
    check_news_not_empty,
]

COMMIT_BUILD_STEPS = [
    discover_commit_build,
    wait_for_commit_build,
]

MILESTONE_STEPS = [
    close_milestone,
    open_next_milestone,
]

ANNOUNCE_START_STEPS = [announce_release_build_start]

NEWS_TAGS_STEPS = [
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
]

TAGGED_BUILD_STEPS = [
    discover_tagged_build,
    wait_for_tagged_build,
]

DEPLOY_STEPS = [
    deploy_to_bookdown,
]

PR_STEPS = [wait_for_release_pull_request_to_merge]

ANNOUCE_COMPLETE_STEPS = [announce_release_build_complete]

STEPS = (
    BUILD_PREP_STEPS
    + COMMIT_BUILD_STEPS
    + MILESTONE_STEPS
    + ANNOUNCE_START_STEPS
    + NEWS_TAGS_STEPS
    + TAGGED_BUILD_STEPS
    + DEPLOY_STEPS
    + PR_STEPS
    + ANNOUCE_COMPLETE_STEPS
)

# for testing
# STEPS = [
#     check_working_dir,
#     check_duplicate_tag,
# ]

program_help = f"""
Use this script to bulid a Connect release.

Before Running
==============
* Get the release number from stakeholders / product manager.
* Identify the commit to release, if it's not the tip of the {MAIN} branch.
* Create the file scripts/release/release.env defining these variables:

GITHUB_TOKEN=<a GitHub personal access token that you have created>
JENKINS_USERNAME=<your Jenkins username, typically your email address>
JENKINS_TOKEN=<a Jenkins API token that you have created>
SLACK_WEBHOOK=<the Slack webhook defined for the release bot>

The SLACK_WEBHOOK is available in Keybase in the file
"Slack release bot webhook".

While Running
=============
The script will perform commits and pushes. If you have
a hardware security key that requires authorization, you may need to
provide it several times.

Errors
======
If a step fails, you can resume at that point to retry the failed step.
Step numbers are included in the output; specify the failed step number
using the --step argument.

If you are resuming after the step labeled "Getting target commit",
you will need to specify the commit using the --commit argument.
You can find the correct commit ID in the output of that step in the
prior run.

Do not attempt to re-run steps that have succeeded.
"""


def setup():
    parser = argparse.ArgumentParser(
        description="Build a Connect release.",
        epilog=program_help,
        formatter_class=argparse.RawDescriptionHelpFormatter,
    )
    parser.add_argument(
        "release",
        type=release_number,
        help='Release number. Must be of the form "a.b.c" or "a.b.c.d".',
    )
    parser.add_argument(
        "--commit",
        type=str,
        help="Required. Specify the git commit for the release.",
    )
    parser.add_argument(
        "--past",
        action="store_true",
        default=False,
        help="Release is a patch against a past edition; not the most current.",
    )
    parser.add_argument(
        "--step",
        type=int,
        choices=range(0, len(STEPS)),
        default=0,
        help="Resume at the specified step.",
        metavar="STEP",
    )
    args = parser.parse_args()

    if args.commit is None:
        print("You must specify --commit")
        sys.exit(1)

    args.tagname = "v" + args.release
    args.connect_repo = CONNECT_REPO

    args.env_github_token = read_env_github_token()
    args.env_jenkins_username = read_env_jenkins_username()
    args.env_jenkins_token = read_env_jenkins_token()
    args.env_slack_webhook = read_env_slack_webhook()

    return args


def run(steps, args):

    print(f"Starting release build for {args.release}")

    output_writer = OutputWriter()

    # Iterate over the requested steps, keeping step numbers
    # consistent across runs.
    for i in range(args.step, len(steps)):
        # Pass the command line arguments as keyword args
        # to simplify accessing them in each step function.
        # Include `args` itself so steps can modify if needed.
        steps[i](output_writer, i, **(args.__dict__), args=args)

    print(f"Finished building release {args.release}")


if __name__ == "__main__":
    run(STEPS, setup())
