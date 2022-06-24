#!/usr/bin/env bash

# version.sh
#
# This script reads, and updates, official RStudio Workbench JupyterLab Extension build numbers,
# based on information stored in S3 and observed in the local repository.
# 
# Every build of the RStudio JupyterLab Extension results in a new patch release,
# formatted as:
#
#    major.minor.patch
# 
#    On S3, the file 'ext-patch.csv' contains a list of commits and their associated patch 
#    versions as a baseline for determining future patch versions.

# The script is typically used by the build script to bump the build versions,
# but it can also be invoked manually. Pass "debug" as the last parameter to
# see what the script would do (in this mode debug output is written and no
# changes are saved to S3).

# abort on error
set -e

if [[ "$#" -lt 2 ]]; then
    echo "Usage: version.sh [get|bump] [major.minor] [debug]"
    exit 1
fi

# read arguments
ACTION=$1
VERSION=$2
if [[ "$3" == "debug" ]]; then
    DEBUG=true
else
    DEBUG=false
fi

function log() { 
    if [[ $DEBUG = true ]]; then 
        echo "$@"
    fi
}

if [[ $DEBUG = false ]]; then
    EXTRA_CP_ARGS=--quiet
fi

# get historical versions from AWS; this file is a CSV that
# contains each commit and the patch version associated with it
aws s3 cp s3://rstudio-ide-build/workbench-jupyterlab/version/$VERSION/ext-patch.csv /tmp/ext-patch.csv $EXTRA_CP_ARGS


COMMITS=($(git log --pretty=format:"%H" -n 100))

# read the CSV listing commits and associated patch releases
MAX_PATCH=0
while read HISTORY; do
    ENTRY=(${HISTORY//,/ })
    ENTRY_COMMIT=${ENTRY[0]}
    ENTRY_PATCH=${ENTRY[1]}

    # record the highest patch we've seen so far
    if [[ $MAX_PATCH -lt $ENTRY_PATCH ]]; then
        MAX_PATCH=$ENTRY_PATCH
    fi

    # check this entry to see if it corresponds to a commit in our history
    for i in "${!COMMITS[@]}"; do
        if [[ "${COMMITS[$i]}" == "$ENTRY_COMMIT" ]]; then
            PATCH_INDEX=$i
            PATCH=${ENTRY[1]}
            log "Found patch version $PATCH at revision $PATCH_INDEX ($ENTRY_COMMIT)"
            break
        fi
    done

    # if we found a patch release, we're done
    if [[ -n "$PATCH" ]]; then
        break
    fi
done < /tmp/ext-patch.csv

# did we find a patch version? if not, just use the highest one we found
if [[ -z "$PATCH" ]]; then
    log "Warning: no patch found for commit ${COMMITS[0]}; presuming $MAX_PATCH"
    PATCH=$MAX_PATCH
    PATCH_INDEX=1
fi

# now figure out what we were asked to do
case "$ACTION" in
    get)
        echo "$VERSION.$PATCH";;
    
    bump)
        # don't bump version if HEAD is already versioned
        if [ "$PATCH_INDEX" == "0" ]; then
            log "Not bumping version (HEAD is at $VERSION.$PATCH)"
            echo "$VERSION.$PATCH"
            exit 0
        fi

        # record date for timestamp in CSV
        TIMESTAMP=$(date -u '+%Y-%m-%d %H:%M:%S')
        # increment to highest observed patch release
        PATCH=$(($MAX_PATCH+1))

        EXT_VERSION="$VERSION.$PATCH"

        log "Creating new patch release $EXT_VERSION"

        # write temporary file marking all commits until the last known one as
        # belonging to this build
        rm -f /tmp/history-prepend.csv && touch /tmp/history-prepend.csv
        for ((i = 0; i <= PATCH_INDEX - 1; i++)); do
            log "Marking commit ${COMMITS[$i]} for patch $EXT_VERSION"     
            echo "${COMMITS[$i]},$PATCH,$TIMESTAMP" >> /tmp/history-prepend.csv
        done

        # now prepend and push to s3
        cat /tmp/history-prepend.csv /tmp/ext-patch.csv > /tmp/ext-updated.csv
        if [[ $DEBUG = true ]]; then
            echo "Push updated patch history to S3 and git"
        else
            # upload to s3
                aws s3 cp /tmp/ext-updated.csv s3://rstudio-ide-build/workbench-jupyterlab/version/$VERSION/ext-patch.csv --quiet
            fi

        # echo newly created version
            echo "$EXT_VERSION"
    esac
