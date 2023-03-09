#!/bin/bash

# Runs acl tests against either nfs3 or nfs4 depending on system config

test-rserver-acls -d 1
test-rserver-acls -d 2
test-rserver-acls -d 3
test-rserver-acls -d 4

