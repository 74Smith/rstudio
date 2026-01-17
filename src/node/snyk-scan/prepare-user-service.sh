#!/bin/bash

# welcome to brittle scripts land
pushd ../../../src/go/user_service
cp ../../cpp/server/db/CreateTables.sqlite ./store/CreateTables.sqlite
cp ../../cpp/server/db/CreateTables.postgresql ./store/CreateTables.postgresql
popd
