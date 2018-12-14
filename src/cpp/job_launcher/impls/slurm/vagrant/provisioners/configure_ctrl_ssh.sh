#!/bin/bash

echo "Copying SSH configuration file..."
cp -f /rstudio/sshd_config /etc/ssh/sshd_config
STATUS=$?
if [[ $STATUS -ne 0 ]]; then
    echo "Error: Unable to copy SSH configuration file."
    exit $STATUS
fi
echo "Done."

echo "Restarting SSH service..."
service ssh restart
STATUS=$?
if [[ $STATUS -ne 0 ]]; then
    echo "Error: Unable to restart SSH service."
    exit $STATUS
fi
echo "Done."
