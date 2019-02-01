#!/bin/bash
echo "Starting slurmctld..."
slurmctld
STATUS=$?
if [[ $STATUS -ne 0 ]]; then
    echo "Unable to start slurmctld: ${STATUS}"
    exit $STATUS
fi
echo "Done."