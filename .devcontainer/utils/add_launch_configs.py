import json
from typing import List
import shutil
import os

LAUNCH_JSON_PATH = ".vscode/launch.json"
LAUNCH_JSON_BACKUP_PATH = ".vscode/launch.json.bak"
LAUNCH_JSON_DEV_CONFIGS_PATH = ".devcontainer/utils/dev_container_launch.json"


def add_launch_configs():
    # Read in dev_container_launcher.json
    # Read in .vscode/launch.json if it exists
    # merge 'em
    # Write out the new .vscode/launch.json

    # The first time we do this, create a backup of the existing launch.json
    # if the backup doesn't exist, create it
    # if it does exist, skip this step
    # first stat the backup file
    if not os.path.exists(LAUNCH_JSON_BACKUP_PATH):
        # check if .vscode/launch.json exists
        if os.path.exists(LAUNCH_JSON_PATH):
            # copy it to the backup file
            shutil.copyfile(LAUNCH_JSON_PATH, LAUNCH_JSON_BACKUP_PATH)
            print(f"Backup of {LAUNCH_JSON_PATH} created at {LAUNCH_JSON_BACKUP_PATH}")
        else:
            print("No existing {LAUNCH_JSON_PATH} file to back up.")

    dev_container_launch_configs: dict = {}

    with open(LAUNCH_JSON_DEV_CONFIGS_PATH, "r") as f:
        try:
            dev_container_launch_configs = json.load(f)
        except json.JSONDecodeError:
            print(f"Error: {LAUNCH_JSON_DEV_CONFIGS_PATH} is not a valid JSON file.")
            return
        except Exception as e:
            print(f"Error: {e}")
            return
    try:
        with open(LAUNCH_JSON_PATH, "r") as f:
            # Pull out comments, saving their content and the line number
            # they were on, so we can reinsert them later
            jsonString = ""
            comments = []
            for i, line in enumerate(f):
                if line.strip().startswith("//"):
                    comments.append((i, line))
                else:
                    jsonString += line
            print(jsonString)
            launch_configs = json.loads(jsonString)
    except FileNotFoundError:
        pass
    except json.JSONDecodeError as e:
        print(f"Error: {LAUNCH_JSON_PATH} is not a valid JSON file: {e}")
        return
    except Exception as e:
        print(f"Error: {e}")
        return
    # Merge the two dictionaries
    existing_configs: List[dict] = launch_configs.get("configurations", [])
    dev_configs: List[dict] = dev_container_launch_configs.get("configurations", [])
    for config in dev_configs:
        # get index of existing config with same name
        existing_index = next(
            (i for i, c in enumerate(existing_configs) if c["name"] == config["name"]),
            None,
        )
        if existing_index is not None:
            # update existing config
            existing_configs[existing_index] = config
        else:
            # add new config
            existing_configs.append(config)
    with open(LAUNCH_JSON_PATH, "w") as f:
        jsonString = json.dumps(launch_configs, indent=2)
        jsonArr = jsonString.splitlines()
        for comment in comments:
            line_num, comment_text = comment
            jsonArr.insert(line_num, comment_text.rstrip())
        jsonString = "\n".join(jsonArr)
        f.write(jsonString)
    print(f"Updated launch configurations to {LAUNCH_JSON_PATH}.")


# For testing purposes
if __name__ == "__main__":
    add_launch_configs()
