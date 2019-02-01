#!/bin/bash

HOSTNAME=$(hostname)
echo "Starting slurmd on $HOSTNAME..."
slurmd
STATUS=$?
if [[ $STATUS -ne 0 ]]; then
    echo "Unable to start slurmd: ${STATUS}"
    exit $STATUS
fi
echo "Done."