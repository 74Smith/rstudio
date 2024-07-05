## Api tests

Probably should move this to the rstudio-ide-automation repo as it need a
running workbench.

Steps to run:

* Edit test-tokens.sh to make sure it points to valid users on the system
* Run add-api-tokens.sh script with privs on the system to create the test tokens 
* Run test-version.sh to test the version api
* Run api-test.sh to test the other apis

