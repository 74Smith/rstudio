#!/usr/bin/env python3
import calendar
import os
import re
import shutil
import subprocess
import sys
import time
import yaml

from json.decoder import JSONDecodeError
from datetime import date
from os.path import abspath, dirname, exists, join
from typing import Any, Optional

import requests
from api4jenkins import Jenkins  # type: ignore[import-untyped]
from dataclasses import dataclass

GHA_POLL_INTERVAL = 10
GHA_MAX_WAIT_SECONDS = 45

CONNECT_BOTS_CHANNEL = ""
CONNECT_CHANNEL = ""
SUPPORT_CHANNEL = ""

JENKINS_URL = "https://build.posit.it"
JENKINS_POLL_INTERVAL = 10

CONNECT_REPO_NAME = ""

DOCS_VARIABLES_URL = ""


def local_path(path: Any) -> str:
    """Returns an absolute path relative to this script."""
    return abspath(join(dirname(__file__), path))


class EnvFileSyntaxError(Exception):
    def __init__(self, str: Any, lineno: Any) -> None:
        self.str = str
        self.lineno = lineno

    def __str__(self) -> str:
        return "unable to parse the environment line (line: {}) '{}'".format(
            self.lineno, self.str
        )


def read_env_file(filename: Any) -> dict[str, str]:
    """Load a .env file located in the same directory as this script.

    Returns a dictionary of name/value bindings read from the file.
    Note that the release.env file is gitignored so the secrets
    will not be committed.
    """
    env_file = local_path(filename)
    bindings: dict[str, str] = {}
    if exists(env_file):
        # todo: using non-global env variable access makes this print excessively,
        # but its good to see where variables are coming from
        # print(f"Using env file {env_file}")
        with open(env_file, "r") as f:
            for index, line in enumerate(f.readlines()):
                # skip comments and empty lines
                if str.strip(line).startswith("#") or str.strip(line) == "":
                    continue
                try:
                    key, value = map(str.strip, line.split("=", 1))
                except ValueError:
                    raise EnvFileSyntaxError(str.strip(line), index + 1)
                bindings[key] = value
    return bindings


def getenv(bindings: Any, name: Any) -> Any:
    """Look up an environment variable.

    Values from the environment have precedence,
    followed by values from the release.env file.
    """
    value = os.environ.get(name) or bindings.get(name)
    if value is None:
         raise ValueError(
            f"{name} was not found in the environment. Use:\n"
            f"    export {name}=...\n"
            "or create a release.env file before running this script."
        )

    return value


def env_bindings() -> Any:
    return read_env_file("release.env")


def read_env_github_token() -> Any:
    return getenv(env_bindings(), "GITHUB_TOKEN")


def read_env_jenkins_username() -> Any:
    return getenv(env_bindings(), "JENKINS_USERNAME")


def read_env_jenkins_token() -> Any:
    return getenv(env_bindings(), "JENKINS_TOKEN")


def read_env_slack_webhook() -> Any:
    return getenv(env_bindings(), "SLACK_WEBHOOK")


def validate_environment(bindings: dict[str, str]) -> None:
    """Validate that all required environment variables are present.

    Exits with status 1 and a helpful error message if any are missing.
    """
    required_vars = {
        "GITHUB_TOKEN": "A GitHub personal access token with 'repo' scope",
        # TODO: some day we may call upon Jenkins once more
        # "JENKINS_USERNAME": "Your Jenkins username (typically your email)",
        # "JENKINS_TOKEN": "A Jenkins API token"
    }

    missing = []
    for var_name in required_vars.keys():
        value = os.environ.get(var_name) or bindings.get(var_name)
        if not value or value.strip() == "":
            missing.append(var_name)

    if missing:
        print("ERROR: Missing required environment variables for release script.\n")
        print("The following variables must be set in release.env or as environment variables:")
        for var_name, description in required_vars.items():
            status = "[MISSING]" if var_name in missing else "[OK]"
            print(f"  {status} {var_name}: {description}")

        print(f"\nMissing: {', '.join(missing)}")
        print("\nTo fix this:")
        print("1. Create scripts/release/release.env")
        print("2. Add the missing variables:")
        print("   GITHUB_TOKEN=your_token")
        print("   JENKINS_USERNAME=your_username")
        print("   JENKINS_TOKEN=your_token")
        print("3. Ensure the file is in .gitignore")
        sys.exit(1)


# **********************************
# Output
# **********************************


class OutputWriter:
    """Utility class for writing information to the console during the release"""

    def __init__(self, print_fn: Any = print) -> None:
        self.position = 0
        self.label_width = 60
        self.print = print_fn

    def begin(self, step_num: Any, msg: Any, step_func_name: Optional[str] = None) -> None:
        """Start a new progress step with a (brief) description of what it does."""
        step_str = f"[{step_num}]"
        if step_func_name:
            formatted = f"{step_str: <4} {step_func_name} - {msg}..."
        else:
            formatted = f"{step_str: <4}  {msg}..."
        self.print(formatted, end="", flush=True)
        self.position = len(formatted)

    def fill_to(self, new_pos: Any) -> None:
        """Fill to the new position with whitespace."""
        count = new_pos - self.position
        self.print(" " * count, end="", flush=True)
        self.position = new_pos

    def busy_feedback(self, c: Any = ".") -> None:
        """Print to console iteratively to indicate continued work"""
        self.print(c, end="", flush=True)
        self.position += 1

    def success(self, msg: Any = "") -> None:
        """Close out the current step, optionally with a (brief) message to communicate any critical information."""
        self.fill_to(self.label_width)
        self.print(f"[OK]   {msg}", flush=True)
        self.position = 0

    def log(self, msg: Any) -> None:
        """Interrupt the step flow with an important message. Don't do this unless you need to."""
        if self.position != 0:
            self.print(flush=True)
            self.position = 0
        self.print(msg, flush=True)

    def failure(self, msg: Any, exc: Optional[Any] = None) -> None:
        """Fail the process with an informative error message. Optionally include any exception that has occurred."""
        self.fill_to(self.label_width)
        self.print("[ERROR]", flush=True)
        if exc is not None:
            self.print(exc, flush=True)
        self.print(msg, flush=True)
        sys.exit(1)


def github_api_url(repo: Any, path: Any) -> Any:
    return "https://api.github.com/repos/" + repo + path


def github_html_url(repo: Any, *args: Any) -> str:
    return "https://github.com/" + repo + "/" + "/".join(args)


# https://stackoverflow.com/a/12965468/5636271
def github_scopes(github_token: Any) -> Any:
    url = "https://api.github.com/rate_limit"
    headers = dict(
        Accept="application/vnd.github.v3+json",
        Authorization="Token " + github_token,
    )
    response = requests.request("GET", url, headers=headers)
    response.raise_for_status()
    return response.headers.get("X-OAuth-Scopes", "")


def github_request(github_token: Any, repo: Any, path: Any, method: Any = "GET", data: Optional[Any] = None) -> Any:
    """Make an authenticated request to the github API for our repo."""
    url = github_api_url(repo, path)
    headers = dict(
        Accept="application/vnd.github.v3+json",
        Authorization="Token " + github_token,
    )
    headers["X-Github-Api-Version"] = "2022-11-28"
    response = requests.request(method, url, headers=headers, json=data)
    response.raise_for_status()
    try:
        response_json = response.json()
    except JSONDecodeError:
        # We know that the requests was successful. If we get this error, it
        # is because the response contains no JSON (e.g. workflow_dispatch).
        response_json: dict[str, Any] = {}
    return response_json

def github_request_for_commit(github_token: Any, repo: Any, path: Any, method: Any = "GET", data: Optional[Any] = None) -> Any:
    """Make an authenticated request to the github API for our repo."""
    url = github_api_url(repo, path)
    
    print(f"\nMaking GitHub API request to endpoint: {url}\n")
    
    headers = dict(
        Accept="application/vnd.github.v3+json",
        Authorization="Token " + github_token,
    )
    response = requests.request(method, url, headers=headers, json=data)
    
    print(f"\n\nReceived response: {response}\n\n")
    
    if response.status_code == 200:
        try:
            response_json = response.json()
        except JSONDecodeError:
            # We know that the requests was successful. If we get this error, it
            # is because the response contains no JSON (e.g. workflow_dispatch).
            response_json: dict[str, Any] = {}
        return response_json

    # A 404 is okay, it means we haven't sync'd Pro yet
    if response.status_code != 404:
        response.raise_for_status()

    return None
    


def get_github_action_run_for_commit(output_writer: Any, github_token: Any, repo: Any, commit: Any, name: Any, retries: Any = 5) -> Optional[str]:
    """Get the GitHub Actions run for a specified commit.

    This assumes that the build you want to release is in the most recent
    100 runs, since that is the max page size for the runs endpoint.
    """
    limit = 100

    try:
        for _ in range(retries):
            path = f"/actions/runs?event=push&per_page={limit}"
            result = github_request(github_token, repo, path)

            for run in result["workflow_runs"]:
                if run["name"] == name and commit in (
                    run["head_sha"],
                    run["head_branch"],
                ):
                    return run

            time.sleep(3)

        # Caller decides whether this is an error.
        return None
    except Exception as exc:
        output_writer.failure(
            f"Error checking main branch build status for commit {commit}", exc
        )


def get_raw_file_url(local_repo: Any, branch: Any, file_path: Any) -> Any:
    return f"https://raw.githubusercontent.com/{local_repo.repo}/{branch}/{file_path}"


def get_raw_file_contents(github_token: Any, file_url: Any) -> Any:

    headers = dict(
        Authorization="Token " + github_token,
    )

    response = requests.get(file_url, headers=headers)
    response.raise_for_status()
    return response.text


def insert_before(old_str: Any, marker: Any, insert: Any) -> Any:
    before, after = old_str.split(marker, 1)
    return before + insert + marker + after


def insert_after(old_str: Any, marker: Any, insert: Any) -> Any:
    before, after = old_str.split(marker, 1)
    return before + marker + insert + after


def slack_notification(slack_webhook: Any, msg: Any, channels: Any = [CONNECT_BOTS_CHANNEL]) -> Any:
    """Post a notification message to Slack in the specified channels.

    Channels must be specified by ID, as described in the docs at
    https://api.slack.com/legacy/custom-integrations/messaging/webhooks
    """
    for channel in channels:
        data = {
            "username": "Connect Release Bot",
            "icon_emoji": ":robot_face:",
            "channel": channel,
            "text": msg,
        }
        response = requests.post(slack_webhook, json=data)
        response.raise_for_status()
        if response.text != "ok":
            raise Exception(f"Slack notification on channel '{channel}' failed")


def run_command(cmd: Any, cwd: Optional[Any] = None, env: Optional[dict[str, str]] = None) -> Any:
    """Execute a subprocess and fail the release process if it exits with nonzero status."""

    try:
        subprocess_env = env if env is not None else None
        output = subprocess.check_output(
            cmd, stderr=subprocess.STDOUT, universal_newlines=True, cwd=cwd, env=subprocess_env
        )
        return output
    except subprocess.CalledProcessError as exc:
        cmd_str = " ".join(cmd)
        # todo: fix this instantiation
        OutputWriter().failure(f"command failed: {cmd_str}", exc)


def abbrev_message(s: Any) -> Any:
    """Abbreviate a commit message to first line and shorten the common PR merge prefix"""
    first_line = s.split("\n")[0]
    return first_line.replace("Merge pull request", "PR").replace("rstudio/", "")


def abbrev_sha(s: Any) -> Any:
    """Abbreviate a git hash. Default to 7 which is the limit on GitHub for our repo."""
    return s[:7]

# Matches a Pro version. Ex.) 2023.03.0+123.pro456
pro_version_re = re.compile(r"^\d{4}\.\d{2}\.\d+\+\d+\.pro\d+$")

# Get the release version of an rstudio or rstudio-pro repo according to rstudio-version.sh
def release_version_from_repo(rstudio_repo: Any) -> str:
    script_path = rstudio_repo.file_path("docker/jenkins/rstudio-version.sh")
    if os.path.isfile(script_path):
        # Run the script and capture the stdout
        return run_command(["bash", script_path], cwd=rstudio_repo.path)
    else:
        OutputWriter().failure(f"Failed to get release version from {rstudio_repo}: Could not find {script_path}")
        return ""  # unreachable, but needed for type checker

def release_number(release: Any) -> Any:
    """This is an argparse validator for IDE release numbers.

    It must return a validated value, or raise ValueError if
    the user-supplied string is not valid.
    """
    if pro_version_re.match(release):
        return release
    raise ValueError(f"{release} is not a valid release number")


def is_hotpatch(release: Any) -> bool:
    return release.split(".")[-1] != "0"


def short_version(release: Any) -> str:
    """Return the short (primary) version for a release.

    This is the yyyy.mm.p part of the release, stripping off the OS & Pro build suffix.
    Ex.) 2023.03.0
    """
    parts = release.split("+")
    return parts[0]


def version_build_number(release: Any) -> Any:
    """Return the build number for a release.

    This is the number following the plus sign and short version and preceding the pro suffix.
    """
    match = re.search(r'\+(\d+)\.pro', release)
    if match is None:
        raise ValueError(f"Invalid release format: {release}")
    return match.group(1)


def version_pro_number(release: Any) -> Any:
    """Return the pro suffix for a release.

    This is the number following the word 'pro'.
    """
    match = re.search(r'\.pro(\d+)', release)
    if match is None:
        raise ValueError(f"Invalid release format: {release}")
    return match.group(1)


def file_version(release: Any) -> Any:
    """Return the fileversion for a release.

    This simply replaces the '+' with a '-'.
    Ex.) 2023.03.0-123.pro4
    """
    fileversion = release.replace('+', '-')
    return fileversion


def release_date() -> Any:
    """Return today's date as a string formatted as textual month, day and year.

    Ex.) March 14, 2023
    """
    return f"{date.today():%B %d, %Y}"


def release_branch(flower_name: Any) -> str:
    """Return the name of the release branch as "rel-flower-name".

    Ex.) rel-cherry-blossom
    """
    return f"rel-{flower_name}"


def os_tag_name(tagname: Any) -> str:
    """Returns the open source version of the release tag.

    Ex.) "v2023.03.0+123"
    """
    return tagname.rsplit(".", 1)[0]


def flower_name_pretty(flower_name: Any) -> str:
    parts = flower_name.split("-")
    return " ".join(parts).title()


def end_of_support(short_release: Any) -> Any:
    year, month = map(int, short_release.split("."))
    end_year, end_month = (year + 1, month + 6)
    if end_month > 12:
        end_year += 1
        end_month -= 12

    last_day_of_month = calendar.monthrange(end_year, end_month)[1]
    support_date = date(end_year, end_month, last_day_of_month)
    return support_date


def get_next_release(release: Any) -> Any:
    """Return the next release after the specified release."""
    parts = list(map(int, release.split(".")))
    year, month = parts[:2]
    if month == 12:
        month = 1
        year += 1
    else:
        month += 1
    return f"{year:04d}.{month:02d}.0"


def get_next_hotpatch_release(release: Any) -> Any:
    """Increments input release to the upcoming hotpatch version"""
    parts = list(map(int, release.split(".")))
    year, month = parts[:2]
    hotpatch = parts[2]
    hotpatch += 1
    return f"{year:04d}.{month:02d}.{hotpatch}"


def get_previous_public_release(github_token: Any) -> Any:
    """Reads the full_version value from the yaml file located at the DOCS_VARIABLES_URL endpoint"""

    headers = dict(
        Authorization="Token " + github_token,
    )
    response = requests.get(DOCS_VARIABLES_URL, headers=headers)
    response.raise_for_status()
    data = yaml.safe_load(response.text)
    return data["rsc"]["full_version"]


def get_jenkins_server(jenkins_username: Any, jenkins_token: Any) -> Any:
    return Jenkins(JENKINS_URL, auth=(jenkins_username, jenkins_token))  # type: ignore[no-any-return]


def run_jenkins_build(output_writer: Any, jenkins_username: Any, jenkins_token: Any, job_name: Any, **parameters: Any) -> Any:
    build = None
    try:
        j = get_jenkins_server(jenkins_username, jenkins_token)
        job = j.get_job(job_name)

        item = job.build(**parameters)
        build = None

        while not build:
            build = item.get_build()
            if not build:
                time.sleep(1)

        while build.building:
            build = item.get_build()
            time.sleep(JENKINS_POLL_INTERVAL)

        if build.result == "SUCCESS":
            output_writer.success(f"Build {build.number}: {build.url}")
        else:
            output_writer.failure(f"Jenkins build failed: {build.url}")

        return build
    except Exception as exc:
        build_url = build.url if build else "unknown"
        output_writer.failure(f"Error trying to run Jenkins build: {build_url}", exc)


def run_github_actions_workflow(output_writer: Any, github_token: Any, repo_name: Any, workflow_name: Any, inputs: Any, tagname: Any) -> Any:
    """
    Runs a github actions workflow
    :param workflow_name: name of the workflow file, without the `.yml` suffix. e.g.: `docs` for
    `.github/workflows/docs.yml`
    :type workflow_name: str
    :param inputs: Workflow inputs in dict format. TIP: use `github_boolean` for any values typed `boolean` in the
    github workflow. Some of our workflows use string "1" and "0" for booleans- use `numstring_boolean` for this!
    :type inputs: dict
    :param tagname: Tag name or other ref to run a workflow on
    :type tagname: str
    """
    path = f"/actions/workflows/{workflow_name}.yml/dispatches"
    data = {
        "ref": tagname,
        "inputs": inputs,
    }
    try:
        result = github_request(github_token, repo_name, path, method="POST", data=data)
        if result == {}:
            output_writer.success()
        else:
            output_writer.failure(f"Failed to run {workflow_name} workflow")
    except Exception as exc:
        error_detail = getattr(exc, 'response', None)
        if error_detail and hasattr(error_detail, 'json'):
            output_writer.failure(
                f"Failed to run {workflow_name} workflow", error_detail.json()
            )
        else:
            output_writer.failure(
                f"Failed to run {workflow_name} workflow", exc
            )


def numstring_boolean(b: Any) -> Any:
    """
    This is a utility function mostly for escrow and bookdown workflows because they need booleans to be
    represented as numeric strings.
    TODO: Fix workflows so that we don't have to do this. Probably move the escrow step to a separate checked-in
    TODO: and testable shell script.
    :param b: serializeable
    :type b: bool
    :return: serialized "1" or "0"
    """
    if b:
        return "1"
    else:
        return "0"


def github_boolean(b: Any) -> Any:
    """
    Github wants booleans to be strings.
    :param b: serializable
    :type b: bool
    :return: "true" or "false"
    :type str
    """
    if b:
        return "true"
    else:
        return "false"


class PRTracker:
    """Tracks all PRs created during the release process for summary reporting."""

    def __init__(self: Any) -> None:
        self.prs: list[dict[str, str]] = []

    def add_pr(self: Any, repo_name: Any, branch_name: Any, pr_url: Any, description: Any) -> None:
        """Add a PR to the tracker."""
        self.prs.append({
            'repo': repo_name,
            'branch': branch_name,
            'url': pr_url,
            'description': description,
        })

    def get_all_prs(self: Any) -> list[dict[str, str]]:
        """Return all tracked PRs."""
        return self.prs

def sanitize_version(version: str) -> str:
    return version.replace('.', '-').replace('+', '-').replace('_', '-')


class WorkflowRunConfig:
    def __init__(self, target_repo: str,  workflow_file_name: str, pr_tracker: PRTracker, * , org_name: str = "rstudio", repo_name: str = "rstudio-pro", ref: str = "main") -> None:
        self.target_repo = target_repo
        self.workflow_file_name = workflow_file_name
        self.pr_tracker = pr_tracker
        self.org_name = org_name
        self.repo_name = repo_name
        self.workflow_repo_name = f"{org_name}/{repo_name}"
        self.ref = ref

class DocsWorkflowRunConfig(WorkflowRunConfig):
    def __init__(self, pro_version: str, pr_tracker: PRTracker) -> None:
        super().__init__(
            "rstudio/docs.rstudio.com",
            "release-update-docs",
            pr_tracker
        )

class RstudioWebWorkflowRunConfig(WorkflowRunConfig):
    def __init__(self, pro_version: str, pr_tracker: PRTracker) -> None:
        super().__init__(
            "rstudio/rstudio-web",
            "release-update-rstudio-web",
            pr_tracker
        )

class DailiesWorkflowRunConfig(WorkflowRunConfig):
    def __init__(self, release: str, pr_tracker: PRTracker) -> None:
        super().__init__(
            "rstudio/latest-builds",
            "release-update-dailies",
            pr_tracker
        )

class HelmChartWorkflowRunConfig(WorkflowRunConfig):
    def __init__(self, release: str, pr_tracker: PRTracker) -> None:
        super().__init__(
            "rstudio/helm",
            "release-update-helm",
            pr_tracker
        )

class DockerProductsWorkflowRunConfig(WorkflowRunConfig):
    def __init__(self, pro_version: str, pr_tracker: PRTracker) -> None:
        super().__init__(
            "rstudio/rstudio-docker-products",
            "release-update-docker-products",
            pr_tracker
        )

class RstudioProWorkflowRunConfig(WorkflowRunConfig):
    def __init__(self, pro_version: str, pr_tracker: PRTracker) -> None:
        super().__init__(
            "rstudio/rstudio-pro",
            "release-update-rstudio-pro",
            pr_tracker
        )

class AwsMainWorkflowRunConfig(WorkflowRunConfig):
    def __init__(self, pro_version: str, pr_tracker: PRTracker) -> None:
        super().__init__(
            "rstudio/aws-main",
            "release-update-aws-main",
            pr_tracker
        )

class RstudioComWorkflowRunConfig(WorkflowRunConfig):
    """Configuration for rstudio-com workflow run."""
    def __init__(self, pro_version: str, pr_tracker: PRTracker) -> None:
        super().__init__(
            "rstudio/rstudio-com",
            "release-update-rstudio-com",
            pr_tracker
        )

def run_workflow_and_track_pr(output_writer: 'OutputWriter', github_token: str, inputs: dict[str, str], config: WorkflowRunConfig) -> Optional[str]:
    """
    Run a GitHub Actions workflow, wait for completion, and optionally retrieve/track the PR it creates.

    :param config: WorkflowRunConfig with all parameters
    :return: PR URL if found, None otherwise (or if workflow failed)
    """
    import time

    # Step 1: Dispatch the workflow
    path = f"/actions/workflows/{config.workflow_file_name}.yml/dispatches"
    data = {
        "ref": config.ref,
        "inputs": inputs,
    }
    try:
        result = github_request(github_token, config.workflow_repo_name, path, method="POST", data=data)
        if result != {}:
            output_writer.failure(f"Failed to run {config.workflow_file_name} workflow")
            return None
    except Exception as exc:
        error_detail = getattr(exc, 'response', None)
        if error_detail and hasattr(error_detail, 'json'):
            output_writer.failure(f"Failed to run {config.workflow_file_name} workflow", error_detail.json())
        else:
            output_writer.failure(f"Failed to run {config.workflow_file_name} workflow", exc)
        return None

    # Poll for the workflow run to appear
    run = None
    max_attempts = GHA_MAX_WAIT_SECONDS // 3  # Check every 3 seconds

    for _ in range(max_attempts):
        time.sleep(3)
        path = f"/actions/workflows/{config.workflow_file_name}.yml/runs?event=workflow_dispatch&per_page=5"
        result = github_request(github_token, config.workflow_repo_name, path)

        workflow_runs = result.get("workflow_runs", [])
        if workflow_runs:
            run = workflow_runs[0]
            break

    if not run:
        output_writer.failure(f"Could not find workflow run for {config.workflow_file_name} after {GHA_MAX_WAIT_SECONDS} seconds")
        return None

    while run["status"] != "completed":
        output_writer.busy_feedback()
        time.sleep(GHA_POLL_INTERVAL)
        run = github_request(
            github_token,
            config.workflow_repo_name,
            f"/actions/runs/{run['id']}"
        )

    if run["conclusion"] != "success":
        output_writer.failure(f"Workflow {run['conclusion']}: {run['html_url']}")
        return None

    # After workflow completes successfully, get job outputs
    run_id = run["id"]

    # Query the workflow run to get outputs (they're at the run level, not job level)
    run_detail = github_request(github_token, config.workflow_repo_name, f"/actions/runs/{run_id}")
    pr_url = run_detail.get("outputs", {}).get("pr-url")

    if pr_url:
        # Derive description from workflow info
        pr_description = f"{config.workflow_file_name} update in {config.target_repo}"

        config.pr_tracker.add_pr(
            config.target_repo,
            "",  # Don't need branch since we get PR from workflow outputs
            pr_url,
            pr_description
        )
        output_writer.success(pr_url)
        return pr_url
    else:
        # PR may not exist in dry-run mode
        output_writer.success(f"Workflow completed: {run['html_url']}")
        return run['html_url']


# **********************************
# Git Primitive Helpers
# **********************************


def get_head_commit(local_repo: Any) -> str:
    return local_repo.get_commit("HEAD")


def clone_repo(output_writer: Any, step_num: Any, local_repo: Any) -> Any:
    output_writer.begin(step_num, f"Cloning {local_repo.repo}")
    local_repo.clone()
    output_writer.success()


def checkout_new_branch(output_writer: Any, step_num: Any, local_repo: Any, branch_name: Any, commit: Any, begin_override: Optional[Any] = None) -> Any:
    begin_message = f"Creating branch {branch_name}"
    if begin_override is not None:
        begin_message = begin_override

    output_writer.begin(step_num, begin_message)
    local_repo.checkout_new_branch(branch_name, commit)
    output_writer.success()

    
def checkout_branch(output_writer: Any, step_num: Any, local_repo: Any, branch_name: Any, begin_override: Optional[Any] = None) -> Any:
    begin_message = f"Checking out branch {branch_name}"
    if begin_override is not None:
        begin_message = begin_override

    output_writer.begin(step_num, begin_message)
    local_repo.checkout_branch(branch_name)
    output_writer.success()


def commit_branch(output_writer: Any, step_num: Any, local_repo: Any, commit_files: Any, release: Any, begin_override: Optional[Any] = None, message_override: Optional[Any] = None) -> Any:

    begin_message = f"Committing {local_repo.repo}"
    if begin_override is not None:
        begin_message = begin_override

    output_writer.begin(step_num, begin_message)

    commit_message = f"Bump IDE to version {release}"
    if message_override is not None:
        commit_message = message_override

    local_repo.commit_files(commit_files, commit_message)
    output_writer.success()


def push_branch(output_writer: Any, step_num: Any, local_repo: Any) -> Any:
    output_writer.begin(step_num, f"Pushing {local_repo.repo}")
    local_repo.push_current_branch()
    output_writer.success()


def open_draft_pr(output_writer: Any, step_num: Any, local_repo: Any, release: Any, title_override: Optional[Any] = None, body: Optional[Any] = None, base: Optional[Any] = None) -> Any:
    output_writer.begin(step_num, f"Opening Draft PR for {local_repo.repo}")
    
    pr_title = f"Bump IDE to version {release}"
    if title_override is not None:
        pr_title = title_override

    if base is None:
        base = local_repo.main
    
    result = local_repo.open_pull_request(pr_title, base, body, True)
    output_writer.success(result["html_url"])


def open_pr(output_writer: Any, step_num: Any, local_repo: Any, release: Any, title_override: Optional[Any] = None, body: Optional[Any] = None) -> Any:
    output_writer.begin(step_num, f"Opening PR for {local_repo.repo}")
    pr_title = f"Bump IDE to version {release}"
    if title_override is not None:
        pr_title = title_override
    result = local_repo.open_pull_request(pr_title, body)
    output_writer.success(result["html_url"])


def merge_pr(output_writer: Any, step_num: Any, local_repo: Any, branch_name: Any, skip_automerge: Any, delete_branch: Any = True) -> Any:
    output_writer.begin(step_num, f"Merging branch {branch_name}")
    if skip_automerge:
        output_writer.success(f"Skipping merge of {branch_name}")
        return

    result = local_repo.merge_pull_request(branch_name)
    if not result["merged"]:
        output_writer.failure()

    if delete_branch:
        if branch_name == local_repo.main:
            output_writer.failure(
                f"Not allowed to delete default branch{local_repo.main}"
            )
            return

        local_repo.checkout_main()
        local_repo.delete_remote_branch(branch_name)
        local_repo.delete_local_branch(branch_name)

    output_writer.success()


# **********************************
# LocalRepo
# **********************************


class LocalRepo:
    def __init__(self, repo: Any, main: Any, current: Any = False,
                 run_command_fn: Any = run_command, *, github_token: Optional[str] = None) -> None:
        self.repo = repo
        self.main = main
        self.github_token = github_token
        self.run_command = run_command_fn

        if current:
            self.path = self.run_command(
                ["git", "rev-parse", "--show-toplevel"]
            ).rstrip()
            self.tempdir = None
        else:
            self.tempdir = abspath("./tmp")
            self.path = join(self.tempdir, self.repo.split("/")[1])
            os.makedirs(self.path, exist_ok=True)

        self.prev_dir = None

    def __str__(self) -> str:
        return f"{self.repo}:{self.main}"

    def _get_auth_env(self) -> Optional[dict[str, str]]:
        """Get environment dict with git credential helper for token authentication."""
        if not self.github_token:
            return None

        env = os.environ.copy()
        env['GIT_ASKPASS'] = 'echo'
        env['GIT_USERNAME'] = 'x-access-token'
        env['GIT_PASSWORD'] = self.github_token
        return env

    def clone(self) -> Any:
        if self.tempdir is None:
            raise ValueError("Can't clone from inside the current repository!")

        self.remove()

        if self.github_token:
            repo_url = f"https://github.com/{self.repo}.git"
            env = self._get_auth_env()
        else:
            repo_url = f"git@github.com:{self.repo}.git"
            env = None

        self.run_command(["git", "clone", "--filter=tree:0", repo_url], cwd=self.tempdir, env=env)
        return self.path

    def remove(self) -> Any:
        if exists(self.path):
            shutil.rmtree(self.path)

    def file_path(self, path: Any) -> Any:
        return join(self.path, path)

    def get_origin(self) -> Any:
        result = self.run_command(["git", "remote", "get-url", "origin"], cwd=self.path)
        return result.rstrip()

    def get_commit(self, ref: Any) -> str:
        result = self.run_command(["git", "rev-parse", ref], cwd=self.path)
        return result.rstrip()

    def fetch(self) -> Any:
        self.run_command(["git", "fetch", "origin", "--tags", self.main], cwd=self.path)

    def has_tag(self, tagname: Any) -> Any:
        tag = self.run_command(
            ["git", "tag", "--list", tagname], cwd=self.path
        ).rstrip()
        return tag != ""

    def create_tag(self, tagname: Any) -> Any:
        self.run_command(
            ["git", "tag", tagname], cwd=self.path
        )

    def delete_tag(self, tagname: Any) -> Any:
        """For use in integration test cleanup"""
        self.run_command(["git", "push", "--delete", "origin", tagname], cwd=self.path)
        self.run_command(["git", "tag", "-d", tagname], cwd=self.path)

    def push_current_branch(self) -> Any:
        env = self._get_auth_env()
        self.run_command(
            ["git", "push", "--no-verify", "-u", "origin", "HEAD"],
            cwd=self.path,
            env=env
        )

    def push_tags(self) -> Any:
        env = self._get_auth_env()
        self.run_command(
            ["git", "push", "--no-verify", "-u", "origin", "--tags"],
            cwd=self.path,
            env=env
        )

    def get_current_branch(self) -> Any:
        name = self.run_command(
            ["git", "rev-parse", "--abbrev-ref", "HEAD"], cwd=self.path
        )
        return name.strip()

    def delete_remote_branch(self, branch_name: Any) -> Any:
        self.run_command(["git", "push", "-d", "origin", branch_name], cwd=self.path)

    def delete_local_branch(self, branch_name: Any) -> Any:
        self.run_command(["git", "branch", "-D", branch_name], cwd=self.path)

    def revert_files(self, files: Any) -> Any:
        self.run_command(["git", "checkout", "--"] + files, cwd=self.path)

    def checkout_main(self) -> Any:
        self.run_command(["git", "reset", "HEAD"], cwd=self.path)
        self.run_command(["git", "stash"], cwd=self.path)
        self.run_command(["git", "checkout", self.main], cwd=self.path)

    def checkout_new_branch(self, branch_name: Any, start_point: Any) -> Any:
        self.run_command(["git", "reset", "HEAD"], cwd=self.path)
        self.run_command(["git", "stash"], cwd=self.path)
        self.run_command(
            ["git", "checkout", "-B", branch_name, start_point], cwd=self.path
        )

    def checkout_branch(self, branch_name: Any) -> Any:
        self.run_command(["git", "reset", "HEAD"], cwd=self.path)
        self.run_command(["git", "stash"], cwd=self.path)
        self.run_command(["git", "checkout", branch_name], cwd=self.path)

    def commit_files(self, files: Any, message: Any) -> Any:

        if isinstance(files, str):
            files = [files]

        self.run_command(["git", "add"] + files, cwd=self.path)

        # Check if there are any changes to commit
        try:
            subprocess.check_output(
                ["git", "diff", "--cached", "--quiet"],
                stderr=subprocess.STDOUT,
                cwd=self.path
            )
            # If we reach here, there are no changes (exit code 0), so skip commit
            return
        except subprocess.CalledProcessError:
            # Exit code 1 means there are changes, so proceed with commit
            pass

        self.run_command(["git", "commit", "--no-verify", "-m", message], cwd=self.path)

    # GitHub methods

    def open_pull_request(self, title: Any, base: Any, body: Optional[Any] = None, is_draft: Any = False) -> Any:
        current_branch = self.get_current_branch()
        data = dict(
            title=title,
            body=body,
            head=current_branch,
            base=base,
            draft=is_draft,
        )
        result = github_request(
            read_env_github_token(), self.repo, "/pulls", method="POST", data=data
        )
        return result

    def get_pull_request_for_branch(self, branch: Any) -> Any:
        org = self.repo.split("/")[0]
        result = github_request(
            read_env_github_token(), self.repo, f"/pulls?state=all&head={org}:{branch}"
        )
        if not result:
            return None
        return result[0]

    def merge_pull_request(self, branch: Any) -> Any:
        pull_request = self.get_pull_request_for_branch(branch)
        number = pull_request["number"]

        result = github_request(
            read_env_github_token(), self.repo, f"/pulls/{number}/merge", method="PUT"
        )
        return result

    def get_commit_for_repo(self, ref: Any) -> Optional[Any]:
        # /repos/{owner}/{repo}/commits/{ref}
        result = github_request_for_commit(
            read_env_github_token(), self.repo, f"/commits/{ref}"
        )

        print(f"\n\njson response: {result}")

        if not result:
            return None
        return result

    def get_commit_url(self, commit: Any) -> str:
        return github_html_url(self.repo, "commit", commit)
