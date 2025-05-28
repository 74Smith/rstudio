#!/bin/bash
# filepath: /workspace/.devcontainer/containers/package-manager/entrypoint.sh

# Start the package manager in the background
/usr/local/bin/startup.sh &

# Store the PID of the package manager process
PM_PID=$!

# Wait for the service to be healthy
max_attempts=30
attempt=0
echo "Waiting for Package Manager to start..."
until [ "$(curl -s -o /dev/null -w "%{http_code}" http://localhost:4242/__api__/repos)" = "200" ] || [ $attempt -eq $max_attempts ]
do
    # Check if the process is still running
    if ! kill -0 $PM_PID 2>/dev/null; then
        echo "Package Manager process died unexpectedly"
        exit 1
    fi
    
    attempt=$((attempt+1))
    echo "Waiting for Package Manager to be ready... ($attempt/$max_attempts)"
    sleep 2
done

if [ $attempt -eq $max_attempts ]; then
    echo "Package Manager failed to start in time"
    exit 1
fi

echo "Package Manager is ready, running initialization script"

# Run the initialization script
/etc/rstudio-pm/init-ppm.sh

wait $PM_PID