#!/bin/bash

echo "Starting RStudio Job Launcher..."
rstudio-launcher start
rstudio-launcher status
STATUS=$?
if [[ $STATUS -ne 0 ]]; then
    echo "Failed to start RStudio Job Launcher."
fi
echo "Done."