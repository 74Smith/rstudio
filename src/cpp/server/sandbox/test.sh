#!/bin/bash
#
# Script that can be used to test rsandbox.
#
# This version mounts scratch directories at /home and /tmp then runs a
# script (passed via stdin) under bash.

set -e

HERE=$(dirname $0)
SANDBOX_HOME=${HERE}/home
SANDBOX_TEMP=${HERE}/temp

mkdir -p ${SANDBOX_HOME}
touch ${SANDBOX_HOME}/this-is-home
mkdir -p ${SANDBOX_TEMP}
touch ${SANDBOX_TEMP}/this-is-temp
cat <<EOF | sudo ${HERE}/rsandbox -U $USER -M ${SANDBOX_HOME}:/home -M ${SANDBOX_TEMP}:/tmp -W /home -- /bin/bash
{
  "context": {
    "username":"vagrant",
    "project":"",
    "id":""
  },
  "password": "",
  "executablePath": "",
  "config": {
    "args": {
    },
    "environment": {
    },
    "stdInput": "echo 'working directory';pwd;ls -altr /home /tmp;echo 'sandboxes are fun.'\n",
    "stdStreamBehavior": 2,
    "priority": 0,
    "memoryLimitBytes": 0.0,
    "stackLimitBytes": 0.0,
    "userProcessesLimit": 0.0,
    "cpuLimit": 0.0,
    "niceLimit": 0.0,
    "filesLimit": 0.0,
    "cpuAffinity": []
  }
}
EOF
