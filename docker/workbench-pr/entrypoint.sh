#!/bin/bash
set -e

# Start supervisord in background
/usr/bin/supervisord -c /etc/supervisor/supervisord.conf

# Keep container alive
sleep infinity
