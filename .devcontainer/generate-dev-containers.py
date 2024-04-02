#!/usr/bin/env python3

import os
import subprocess
import shutil
import json

platforms = ["Jammy-arm64", "Jammy-x86_64", "Focal-x86_64", "Focal-arm64", "Centos7-x86_64", "openSUSE15-x86_64", "RHEL8-x86_64", "RHEL9-arm64", "RHEL9-x86_64"]

# remove existing dev-* directories
for item in os.listdir("."):
    if os.path.isdir(item) and item.startswith("dev-"):
        shutil.rmtree(item)

for platform in platforms:
    print(f"Generating devcontainer.json for {platform}")

    platform_lower = platform.lower()
    platform_dir = f"dev-{platform_lower}"

    os.makedirs(platform_dir, exist_ok=True)

    # infer make parallelism
    if os.uname().sysname == "Darwin":
        # macos; Docker for Mac defaults to half of host's cores
        parallel_jobs = os.cpu_count() // 2
    elif shutil.which("nproc"):
        # linux
        parallel_jobs = int(subprocess.check_output(["nproc", "--all"]).decode())
    else:
        parallel_jobs = None

    # output template to $PLATFORM/devcontainer.json
    with open("template_devcontainer.json") as template_file:
        template = template_file.read()
        template = template.replace("{PLATFORM}", platform)
        template = template.replace("{PLATFORM_LOWERCASE}", platform_lower)
        template = template.replace("{PARALLEL_JOBS}", str(parallel_jobs))

        if os.path.isfile("devcontainer_dev.json"):
            with open("devcontainer_dev.json") as dev_file:
                dev_json = json.load(dev_file)
                template_json = json.loads(template)
                
                # recursively merge devcontainer_dev.json into template_devcontainer.json
                def merge(a, b):
                    for key in b:
                        if key in a and isinstance(a[key], dict) and isinstance(b[key], dict):
                            merge(a[key], b[key])
                        elif key in a and isinstance(a[key], list) and isinstance(b[key], list):
                            a[key] += b[key]
                        else:
                            a[key] = b[key]
                merge(template_json, dev_json)
                template = json.dumps(template_json, indent=4)

        with open(f"{platform_dir}/devcontainer.json", "w") as platform_file:
            platform_file.write(template)

    # move docker-compose-vscode.yml to $PLATFORM_DIR
    shutil.copy("template_docker-compose-vscode.yml", f"{platform_dir}/docker-compose-vscode.yml")

# create init-dev.sh script if it doesn't exist
if not os.path.isfile("init-dev.sh"):
    with open("init-dev.sh", "w") as init_dev_file:
        init_dev_file.write("""#!/usr/bin/env bash

# This script is used for developers to add custom commands to run when initializing a dev container
# It is run by the .devcontainer/Dockerfile""")
    os.chmod("init-dev.sh", 0o755)
