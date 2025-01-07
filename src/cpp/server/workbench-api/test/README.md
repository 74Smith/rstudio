## Api tests

Probably should move this to the rstudio-ide-automation repo as it need a
running workbench.

Steps to run:

1. If not running a fuzzbucket environment, create a file in this directory
called: `test-tokens-local.sh` that overrides
the two variables defined in test-tokens.sh: `SESSION_USER1` (default 'jeff'), the test sample user,
and `SESSION_USER2` (default at) used for creating admin tokens.  Set the `SERVER_URL` unless you are using
http://localhost:8787
```
SESSION_USER1=jvroom
SESSION_USER2=jjv
SERVER_URL=https://...
```
Note that all sessions for `SESSION_USER1` will be stopped at the start of the test and if you
are logged into the server as that user on the homepage, it may affect the test
operation (it should still work, except not if load balancing is in use due to a bug).
2. Run add-api-tokens.sh script with privs on the system to create the test tokens 
3. Run test-version.sh to test the version api
4. Run api-test.sh to test the other apis

Debugging problems:

edit api-test.sh and set `CURL_VERBOSE=-v` or `JSON_VERBOSE=true` or `TEST_VERBOSE=true` to different types of output.

