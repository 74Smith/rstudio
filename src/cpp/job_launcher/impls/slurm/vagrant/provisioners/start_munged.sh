#!/bin/bash

echo "Starting munged..."
/usr/sbin/munged
STATUS=$?
if [[ $STATUS -ne 0 ]]; then
    echo "An error occurred while starting munged: $STATUS"
    exit $STATUS
fi
echo "Done."