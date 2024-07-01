#!/bin/bash

source test-tokens.sh

testGetApi()
{
   method=$1 
   token=$2

   curl -v \
        -H "Content-Type: application/json" \
        -H "Authorization: Bearer $token" \
        "$SERVER_URL/api/$method"
}

USER_TOKEN=AkzveUFq2rqUVoYtAZjkiBK3woM8szOG

testGetApi "version" "$USER_TOKEN"
