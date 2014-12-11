#!/bin/bash

# make sandbox home and temp
SANDBOX_HOME=/home/jjallaire/scratch/shinysandbox
mkdir -p $SANDBOX_HOME
SANDBOX_TEMP=/tmp/sandbox
mkdir -p $SANDBOX_TEMP

# run in this sandbox
sudo ./rsandbox -U $USER -H $SANDBOX_HOME -T $SANDBOX_TEMP -M/opt/foo:/opt/bar -M/opt/snoo:/opt/tar "$@"








