#!/bin/bash

# Use https://bootstrap.pypa.io/get-pip.py or https://bootstrap.pypa.io/pip/Major.Minor/get-pip.py if python Major.Minor version is <= 3.6

PYTHON_MAJOR_VERSION=$(python3 -c 'import sys; print(sys.version_info.major)')
PYTHON_MINOR_VERSION=$(python3 -c 'import sys; print(sys.version_info.minor)')

if [ $PYTHON_MAJOR_VERSION -eq 3 ] && [ $PYTHON_MINOR_VERSION -le 6 ]; then
    curl https://bootstrap.pypa.io/pip/3.6/get-pip.py -o get-pip.py
else
    curl https://bootstrap.pypa.io/get-pip.py -o get-pip.py
fi

python3 get-pip.py

rm get-pip.py
