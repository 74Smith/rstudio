#!/bin/bash

curl -LsSf https://astral.sh/uv/install.sh | sh

/root/.local/bin/uv python install --install-dir /opt/python $PYTHON_VERSIONS

# Rename each python directory to just be the version
for version in $PYTHON_VERSIONS; do
    PYTHON_PATH=$(ls -d /opt/python/*$version* | head -n 1)
    if [ -d "$PYTHON_PATH" ]; then
        echo "Renaming $PYTHON_PATH to /opt/python/$version"
        mv "$PYTHON_PATH" /opt/python/$version
    else
        echo "Directory $PYTHON_PATH does not exist, skipping rename."
    fi
done

# For each python version, install /pwb/requirements.txt
for version in $PYTHON_VERSIONS; do
    echo "Installing requirements for Python $version"
    /opt/python/$version/bin/python -m pip install --upgrade pip
    /opt/python/$version/bin/pip install --break-system-packages -r /pwb/requirements.txt
done
