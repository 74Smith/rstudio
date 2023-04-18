#!/usr/bin/env bash
set -euo pipefail

ENV_DIR=./env

if [[ ! -f "${ENV_DIR}/bin/python" ]]; then
    python3 -m venv "${ENV_DIR}"
    "${ENV_DIR}/bin/pip3" install -r requirements.txt
fi

source "${ENV_DIR}/bin/activate"

exec "$@"
