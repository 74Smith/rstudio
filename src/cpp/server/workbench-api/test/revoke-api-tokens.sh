#!/bin/bash

source test-tokens.sh

sudo rstudio-server revoke-api-token 'user rw test' 
sudo rstudio-server revoke-api-token 'admin rw test'
sudo rstudio-server revoke-api-token 'admin rdonly test'
sudo rstudio-server revoke-api-token 'super-admin rw test'
