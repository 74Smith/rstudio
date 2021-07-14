#!/bin/bash

if [[ -z $1 ]]; then
    echo "No host specified. Usage: ./start_reverse_proxy.sh [HOST] [SSH_KEY] [PORT]"
    exit 1
fi
if [[ -z $2 ]]; then
    echo "No SSH key specified. Usage: ./start_reverse_proxy.sh [HOST] [SSH_KEY] [PORT]"
    exit 1
fi
if [[ -z $3 ]]; then
    echo "No port specified. Usage: ./start_reverse_proxy.sh [HOST] [SSH_KEY] [PORT]"
    exit 1
fi

ssh -i $2 -fnNT -R $3:127.0.0.1:$3 ubuntu@$1&

