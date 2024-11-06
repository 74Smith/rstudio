#!/bin/bash

# wrapper script around the python script of the same name
python -m venv .venv
source .venv/bin/activate
pip install -r requirements.txt
python create-session-omniponents.py "$@"
