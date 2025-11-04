#!/bin/bash
#
# devc: a command-line tool to manage Workbench devcontainers
# devcsh: a command-line tool to run a command in a Workbench devcontainer
#
# Copyright (c) 2025 Posit PBC
#
# Unless you have received this program directly from Posit Software pursuant
# to the terms of a commercial license agreement with Posit Software, then
# this program is licensed to you under the terms of version 3 of the
# GNU Affero General Public License. This program is distributed WITHOUT
# ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
# MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
# AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
#

# find the rstudio-pro repo
if [ -z "$RSTUDIO_REPO" ]; then
  RSTUDIO_REPO=$(realpath ~/rstudio-pro)
  if ! [ -d "$RSTUDIO_REPO" ]; then
    RSTUDIO_REPO=$(realpath ~/rstudio)
    if ! [ -d "$RSTUDIO_REPO" ]; then
      # set it back to the original default for better help messages
      RSTUDIO_REPO=$(realpath ~/rstudio-pro)
    fi
  fi
fi
DEFAULT_BASE="dev-jammy-$(arch)"

# suppress error messages because it'll generate a proper one later
cd $RSTUDIO_REPO 2> /dev/null

# allow specifying an override for the default AWS profile
if [ -n "$DEVC_AWS_PROFILE" ]; then
  export AWS_PROFILE="$DEVC_AWS_PRORILE"
fi

if ! which jq > /dev/null; then
  echo "Error: 'jq' not found"
  exit 1
fi

# find the local IP address
# TODO: this depends on the `ip` command
LOCALHOST=$(ip -j -br addr show noprefixroute scope global | jq -r '.[0].addr_info[0].local')

# if run as `devcsh`, grab the command line and toggle some behaviors
CALLED_AS_DEVCSH=
EXEC_COMMAND=
if [[ "$(basename $0)" == "devcsh" ]]; then
  CALLED_AS_DEVCSH=1
  EXEC_COMMAND="$*"
  if [[ "$EXEC_COMMAND" == "--help" ]] || [[ "$EXEC_COMMAND" == "-h" ]]; then
    echo "Usage: devcsh [COMMAND]"
    echo ""
    echo "Runs COMMAND in a currently-running devcontainer."
    echo ""
    echo "Environment variables:"
    echo "    RSTUDIO_REPO      Path to the rstudio-pro repo (default: ~/rstudio-pro)"
    echo "    DEVC_BASE         Sets the default devcontainer base (default: $DEFAULT_BASE)"
    exit 0
  elif [ -z "$EXEC_COMMAND" ]; then
    # bash is the default command if not otherwise specified
    EXEC_COMMAND=/bin/bash
  fi
fi

# parse command-line options
MUST_LOGIN=
SHUTDOWN=
RESTART=
REBUILD=
NO_SHELL=
EXTRA_FLAGS=
DO_LIST=
# if EXEC_COMMAND is set then devcsh or --exec has consumed the rest of the args already
while [ -z "$EXEC_COMMAND" ] && [ -n "$1" ]; do
  if [[ "$1" == "--stop" ]]; then
    SHUTDOWN=1
  elif [[ "$1" == "--down" ]]; then
    SHUTDOWN=2
  elif [[ "$1" == "--restart" ]]; then
    SHUTDOWN=1
    RESTART=1
  elif [[ "$1" == "--rebuild" ]]; then
    SHUTDOWN=1
    REBUILD=1
    RESTART=1
    EXTRA_FLAGS="$EXTRA_FLAGS --remove-existing-container"
  elif [[ "$1" == "--list" ]]; then
    DO_LIST=1
  elif [[ "$1" == "--no-cache" ]]; then
    EXTRA_FLAGS="$EXTRA_FLAGS --build-no-cache"
  elif [[ "$1" == "--login" ]]; then
    MUST_LOGIN=1
  elif [[ "$1" == "--no-shell" ]]; then
    NO_SHELL=1
  elif [[ "$1" == "--base" ]]; then
    shift
    DEVC_BASE="$1"
  elif [[ "$1" == "--exec" ]]; then
    shift
    EXEC_COMMAND="$*"
    if [ -z "$EXEC_COMMAND" ]; then
      EXEC_COMMAND=/bin/bash
    fi
  elif [[ "$1" == "--help" ]] || [[ "$1" == "-h" ]]; then
    echo "Usage: devc [--stop|--restart|--rebuild] [--login] [--no-cache] [--no-shell] [--base BASE] [--exec [COMMAND]]"
    echo ""
    echo "Options:"
    echo "    --stop      Stops the dev container"
    echo "    --down      Stops and removes the dev container"
    echo "    --restart   Stops and starts the dev container"
    echo "    --login     Forces AWS/Docker login, even if already logged in"
    echo "    --rebuild   Rebuilds the dev container"
    echo "    --no-cache  Ignores the cache when rebuilding"
    echo "    --no-shell  Do not automatically launch a shell in the container"
    echo "    --list      List all running/stopped dev containers"
    echo "    --base      Select a devcontainer base. Options include:"
    FOUND_BASE=
    for base in .devcontainer/*; do
      if [ -f $base/devcontainer.json ]; then
        FOUND_BASE=1
        if [[ "$base" == "$DEFAULT_BASE" ]]; then
          echo "                    $(basename $base) (default)"
        else
          echo "                    $(basename $base)"
        fi
      fi
    done
    if [ -z $FOUND_BASE ]; then
      echo "                    (no configurations found, check RSTUDIO_REPO)"
    fi
    echo "    --exec      Runs COMMAND (default: /bin/bash) in the devcontainer"
    echo ""
    echo "Environment variables:"
    echo "    RSTUDIO_REPO      Path to the rstudio-pro repo (default: ~/rstudio-pro)"
    echo "    DEVC_BASE         Sets the default devcontainer base (default: $DEFAULT_BASE)"
    echo "    DEVC_AWS_PROFILE  Overrides the default AWS profile when logging in"
    echo ""
    echo "If invoked as 'devcsh [COMMAND]', acts like 'devc --exec [COMMAND]'."
    exit 0
  else
    echo "Unknown option: $1"
    exit 1
  fi
  shift
done

# produce an error message if the repo couldn't be found
if ! [ -d "$RSTUDIO_REPO" ]; then
  echo "Could not find rstudio-pro repo. Please set the RSTUDIO_REPO environment variable."
  exit 1
fi

# helper function: returns success if invoked with more than one arg
hasMultipleResults()
{
  [ -z $2 ] && return 1
  return 0
}

# outputs a devcontainer's base identifier
# $1: the Docker container ID
getContainerBase()
{
  CONTAINER_PATH=$(docker inspect $1 --format='json' | jq '.[0].Config.Labels["devcontainer.config_file"]' -r)
  basename $(dirname $CONTAINER_PATH)
}

# if a base wasn't explicitly specified, see if a devcontainer is already running
# if exactly one, pick it; if exactly zero, use the default
IS_RUNNING=
if [ -z "$DEVC_BASE" ]; then
  RUNNING_IDS=$(docker ps -q --filter=label=devcontainer.local_folder=$RSTUDIO_REPO)
  if [ -z "$RUNNING_IDS" ]; then
    DEVC_BASE="$DEFAULT_BASE"
  elif ! hasMultipleResults $RUNNING_IDS; then
    DEVC_BASE="$(getContainerBase $RUNNING_IDS)"
    IS_RUNNING=1
  fi
fi

# If the user asks for a list, iterate over running containers and output the ones that are devcontainers
if [ -n "$DO_LIST" ]; then
  printf "  %-12s  %-25s %-10s %s\n" "ID" "BASE" "STATUS" "PROJECT FOLDER"
  CONTAINER_IDS=$(docker ps -q -a --filter=label=devcontainer.local_folder)
  for i in $CONTAINER_IDS; do
    CONTAINER_INFO=$(docker inspect $i --format=json)
    BASE=$(getContainerBase $i)
    STATUS=$(echo "$CONTAINER_INFO" | jq -r '.[0].State.Status')
    FOLDER=$(echo "$CONTAINER_INFO" | jq -r '.[0].Config.Labels["devcontainer.local_folder"]')
    IS_DEFAULT=" "
    if [[ "$DEVC_BASE" == "$BASE" ]]; then
      IS_DEFAULT="*"
    fi
    printf "%s %s  %-25s %-10s %s\n" "$IS_DEFAULT" $i $BASE $STATUS $FOLDER
  done
  exit 0
fi

# If a base wasn't specified and multiple containers are running, throw an error
if [ -z "$DEVC_BASE" ] && hasMultipleResults $RUNNING_IDS; then
  echo "Multiple running devcontainers found:"
  for i in $RUNNING_IDS; do
    echo "    $i ($(getContainerBase $i))"
  done
  if [ -n "$CALLED_AS_DEVCSH" ]; then
    echo "Please specify a base with the DEVC_BASE environment variable."
  else
    echo "Please specify a base with the DEVC_BASE environment variable or the --base flag."
  fi
  exit 1
fi

# bail out if DEVC_BASE is invalid
if ! [ -f ".devcontainer/$DEVC_BASE/devcontainer.json" ]; then
  echo "Unknown dev container base: $DEVC_BASE"
  exit 1
fi

CONFIG_FILE=$(realpath .devcontainer/$DEVC_BASE/devcontainer.json)

if [ -n "$SHUTDOWN" ]; then
  # handle flags that shut down a container
  # note that these can still be run if the container isn't running
  pushd .devcontainer/containers/workbench-dev > /dev/null
  if [[ "$SHUTDOWN" == "2" ]]; then
    echo "Bringing down containers..."
    docker compose down
  elif [ -n "$REBUILD" ]; then
    echo "Bringing down containers and volumes..."
    docker compose down --volumes
  else
    echo "Stopping containers..."
    docker compose stop
  fi
  if [ -z "$RESTART" ]; then
    exit 0
  fi
  popd > /dev/null
  # obviously the container is not running now
  IS_RUNNING=
elif [ -z "$IS_RUNNING" ]; then
  # if we don't know for sure if the container is running, check
  IS_RUNNING=$(docker ps -q "--filter=label=devcontainer.config_file=$CONFIG_FILE")
fi

# as a safety precaution, devcsh won't auto-start a container
if [ -n "$CALLED_AS_DEVCSH" ] && [ -z "$IS_RUNNING" ]; then
  echo "devcsh: devcontainer not running"
  exit 1
fi

# check AWS login and trigger AWS/Docker logins if necessary
if ! aws sts get-caller-identity --profile $DEVC_AWS_PROFILE > /dev/null; then
  MUST_LOGIN=1
fi
if [ -n "$MUST_LOGIN" ]; then
  echo "Logging in..."
  aws sso login
  docker login -u AWS -p $(aws ecr get-login-password --region us-east-1 --profile $DEVC_AWS_PROFILE) 263245908434.dkr.ecr.us-east-1.amazonaws.com
fi

# start the container if it isn't already running
DEVCONTAINER_FLAGS="--workspace-folder . --config $CONFIG_FILE"
if [ -z "$IS_RUNNING" ]; then
  echo "Starting containers..."
  devcontainer up $DEVCONTAINER_FLAGS $EXTRA_FLAGS
fi

# run a command in the container after it comes up
if [ -z "$NO_SHELL" ]; then
  if [ -z "$CALLED_AS_DEVCSH" ]; then
    # don't give any other output if invoking devcsh so that the output can be captured if needed
    echo "Starting shell..."
  fi
  exec devcontainer exec $DEVCONTAINER_FLAGS -- $EXEC_COMMAND
fi
