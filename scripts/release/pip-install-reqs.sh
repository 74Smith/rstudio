#!/usr/bin/env bash
set -euo pipefail

ENV_DIR=./env
"${ENV_DIR}/bin/pip3" install -r requirements.txt
