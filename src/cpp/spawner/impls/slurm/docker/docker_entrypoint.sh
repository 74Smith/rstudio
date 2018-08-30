#!/bin/bash

# This script is based of the example provided in the docker documentation: https://docs.docker.com/config/containers/multi-service_container/

# Start munged
/etc/init.d/munge start
status=$?
if [[ $status -ne 0 ]]; then
    echo "Failed to start munged: $status"
    exit $status
fi

# Start slurmd
slurmd
status=$?
if [[ $status -ne 0 ]]; then
    echo "Failed to start slurmd: $status"
    cat /var/spool/slurm/slurmd/LOG_slurmd.log
    exit $status
fi

host_name=hostname

# Check that both process are still running
while sleep 60; do
    ps aux | grep munged | grep -q -v grep
    munged_status=$?
    ps aux | grep slurmd | grep -q -v grep
    slurmd_status=$?
    if [[ $munged_status -ne 0 && $slurmd_status -ne 0 ]]; then
        echo "slurmd and munged have both stopped unexpectedly."
        exit 1
    elif [[ $munged_status -ne 0 ]]; then
        echo "munged has stopped unexpectedly."
        exit 1
    elif [[ $slurmd_status -ne 0 ]]; then
        echo "slurmd has stopped unexpectedly."
        cat /var/spool/slurm/slurmd/LOG_slurmd.log
        exit 1
    fi

    python check_node_up.py
    node_registration_status=$?
    if [[ $node_registration_status -ne 0 ]]; then
        echo "slurmd failed to register with slurmctld"
        cat /var/spool/slurm/slurmd/LOG_slurmd.log
        exit 1
    fi
done