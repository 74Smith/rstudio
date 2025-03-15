#!/bin/bash

# Runs acl tests against either nfs3 or nfs4 depending on system config
# See additional options in test-rserver-acls.sh

set -e

./test-rserver-acls.sh -d 1
./test-rserver-acls.sh -d 2
./test-rserver-acls.sh -d 3
./test-rserver-acls.sh -d 4
./test-rserver-acls.sh -d 5

