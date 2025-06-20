#!/bin/bash

# wrapper script around the python script of the same name
python -m venv /tmp/.venv
source /tmp/.venv/bin/activate
pip install -r requirements.txt
python create-session-omniponents.py "$@"
