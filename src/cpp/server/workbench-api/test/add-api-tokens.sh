#!/bin/bash

source test-tokens.sh

sudo rstudio-server generate-api-token user 'user rw test' $SESSION_USER1  --token $USER_TOKEN
sudo rstudio-server generate-api-token admin 'admin rw test' $SESSION_USER2 --token $ADMIN_TOKEN
sudo rstudio-server generate-api-token admin 'admin rdonly test' $SESSION_USER2 --token $ADMIN_READ_ONLY_TOKEN --read-only
sudo rstudio-server generate-api-token super-admin 'super-admin rw test' $SESSION_USER2  --token $SUPER_ADMIN_TOKEN
sudo rstudio-server generate-api-token admin 'admin no user rd test' --token $NOUSER_TOKEN --read-only

# Create the test file used by the workbench jobs test
JOB_TEST_FILE="~${SESSION_USER1}/JobTest.R"

if [ ! -r "$JOB_TEST_FILE" ] ; then
   echo "Creating JobTest.R for $SESSION_USER1"
   cat > $JOB_TEST_FILE << EOF
   print("Starting job test")
   Sys.sleep(5)
   print("Ending job test")
EOF
fi
