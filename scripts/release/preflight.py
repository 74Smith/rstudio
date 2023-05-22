from release_common import (
    read_env_github_token,
    read_env_jenkins_username,
    read_env_jenkins_token,
    read_env_slack_webhook,
    github_scopes,
    get_jenkins_server,
    slack_notification,
)

print("Validating that we have proper credentials for the release process...")

is_passing = True

env_github_token = read_env_github_token()
env_jenkins_username = read_env_jenkins_username()
env_jenkins_token = read_env_jenkins_token()
#env_slack_webhook = read_env_slack_webhook()

github_scopes_result = github_scopes(env_github_token)
for requirement in ["admin:repo", "repo", "workflow"]:
    if requirement in github_scopes_result:
        print("[PASS] Github Token supports scope {}".format(requirement))
    else:
        print("[FAIL] Github Token missing scope {}".format(requirement))
        is_passing = False
try:
    jenkins = get_jenkins_server(env_jenkins_username, env_jenkins_token)
    jenkins_version = jenkins.version
    print("[PASS] Jenkins reports version: {}".format(jenkins_version))
except Exception as e:
    print("[FAIL] Couldn't reach Jenkins server: {}".format(str(e)))
    is_passing = False
#TODO: uncomment when ready to implement slack notifications
""" try:
    slack_notification(
        env_slack_webhook,
        ":white_check_mark: This is a test notification. Everything checks out!",
    )
    print("[PASS] Slack webhook successfully sent a test notification")
except Exception as e:
    print("[FAIL] Slack webhook failed to send a test notification: {}".format(str(e)))
    is_passing = False """

if not is_passing:
    print("Some checks didn't pass. Check your release environment file.")
else:
    print("All checks passed successfully. You're ready to release!")
