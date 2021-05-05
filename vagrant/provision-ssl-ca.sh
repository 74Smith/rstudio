#!/usr/bin/env bash

# This script does not need to be run during normal SSL setup. It can be used
# to generate new root CA keys if they need to be rotated.

# generate a CA key
openssl genrsa -out vagrant.internal.key 2048

# generate a CA PEM file
openssl req \
    -x509 \
    -new \
    -nodes \
    -key vagrant.internal.key \
    -subj "/C=US/ST=Washington/L=Seattle/O=RStudio" \
    -sha256 \
    -days 825 \
    -out vagrant.internal.pem

