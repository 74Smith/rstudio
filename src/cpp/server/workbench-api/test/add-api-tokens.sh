#!/bin/bash

source test-tokens.sh

sudo rstudio-server generate-api-token user 'user rw test' $SESSION_USER1  --token $USER_TOKEN
sudo rstudio-server generate-api-token admin 'admin rw test' $SESSION_USER2 --token $ADMIN_TOKEN
sudo rstudio-server generate-api-token admin 'admin rdonly test' $SESSION_USER2 --token $ADMIN_READ_ONLY_TOKEN
sudo rstudio-server generate-api-token super-admin 'super-admin rw test' $SESSION_USER2  --token $SUPER_ADMIN_TOKEN
