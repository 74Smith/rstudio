#!/bin/bash

# Arguments ========================================================================================
IMAGE_NAME=""
NODE_COUNT=1

shopt -s nocasematch
while [[ $1 != "" ]]; do
    kvPair=($(echo $1 | tr "=" " "))
    case ${kvPair[0]} in
        "IMAGE")
            IMAGE_NAME=($(echo ${kvPair[1]} | awk '{ gsub(/:/, " "); print }'))
            ;;
        "NODE_COUNT")
            NODE_COUNT=expr ${kvPair[1]} + 0
            STATUS = $?
            if [[ $STATUS -ne 0 ]]; then
                echo "Error: Invalid NODE_COUNT argument (${kvPair[1]}). NODE_COUNT must be an integer"
                exit $STATUS
            fi
            ;;
        "help")
            echo "Usage: ./add_node.sh [OPTIONS]"
            echo "  OPTIONS:"
            echo "      help                Display this menu." 
            echo "      image               The label of the docker image to use, usually in the format \"repository\":\"tag\". Required."
            echo "      node_count          The desired number of slurm nodes to add. Default: 1."
            ;;
        *)
            echo "Warning: Unknown argument (${kvPair[0]}=${kvPair[1]}). Skipping."
    esac
    shift
done    
shopt -s casematch

# Constants
$DOCKER_RUN_OPT_TEMPLATE="--name %name% --hostname %name% -d -m 100M ${IMAGE_NAME[0]}:${IMAGE_NAME[1]}"

# Add Nodes ========================================================================================
# Check for the image
echo "Checking for docker image ${IMAGE_NAME[0]}:${IMAGE_NAME[1]}..."
docker images | grep ${IMAGE_NAME[0]} | grep ${IMAGE_NAME[1]}
if [[ $? -ne 0 ]]; then
    echo "Cannot find specified image."
    exit 1
fi
echo "Done."

# Find the set of all used node numbers.
echo "Finding existing nodes..."
NODES=($(python get_next_node.py | awk '{ gsub(":", " "); print }'))
echo "Done."

"Adding nodes..."
ADDED_NODES=0
if [[ ${NODES[1]} -ne "" ]]; then
    I=0
    SKIPPED_NODES=($(echo ${NODES[1]} | awk '{ gsub(",", " "); print }'))
    while [[ $ADDED_NODES -lt $NODE_COUNT && $I -lt ${#SKIPPED_NODES[@]} ]]; do
        NODE_NAME="node${SKIPPED_NODES[$I]}"
        docker run $(echo $DOCKER_RUN_OPT_TEMPLATE | awk -v node_name=${NODE_NAME} '{ gsub(/%name%/, node_name); print }')
        STATUS=$?
        if [[ $STATUS -ne 0 ]]; then
            echo "Unable to start node ${NODE_NAME}: ${STATUS}"
            exit $STATUS
        fi

        echo "Added node ${NODE_NAME}."
        ADDED_NODES+=1
        I+=1
    done
fi

CURR_NUM=$(expr ${NODES[0]} + 1)
while [[ $ADDED_NODES -lt $NODE_COUNT && $CURR_NUM -lt 101 ]]; do
    NODE_NAME="node${CURR_NUM}"
    docker run $(echo $DOCKER_RUN_OPT_TEMPLATE | awk -v node_name=${NODE_NAME} '{ gsub(/%name%/, node_name); print }')
    STATUS=$?
    if [[ $STATUS -ne 0 ]]; then
        echo "Unable to start node ${NODE_NAME}: ${STATUS}"
        exit $STATUS
    fi

    echo "Added node ${NODE_NAME}."
    ADDED_NODES+=1
    START_NODE+=1
done
echo "Done."
