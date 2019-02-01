#!/bin/bash

echo "Starting RStudio Job Launcher..."
rstudio-launcher start
STATUS=$?
if [[ $STATUS -ne 0 ]]; then
    echo "Failed to start RStudio Job Launcher: $STATUS"
    exit $STATUS
fi
echo "Done."