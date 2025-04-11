#!/bin/bash

JSON_VERBOSE=false

source test-tokens.sh

numErrors=0
numSuccess=0


reportError()
{
   echo "Error during test: $CURRENT_TEST $1"
   numErrors=$(($numErrors + 1))
}

testGetApi()
{
   method=$1 
   token=$2
   expectedStatus=$3
   if [ "$expectedStatus" == "" ] ; then
     expectedStatus="200"
   fi

   TEST_RESP_OUT="/tmp/api-test-resp-out.$$"
   TEST_CURL_OUT="/tmp/api-test-curl-out.$$"

   curl $CURL_EXTRA_ARGS \
        --write-out "Http response status: %{http_code}\nResponse time: %{time_total}\n" \
        --output "$TEST_RESP_OUT" \
        -H "Content-Type: application/json" \
        -H "Authorization: Bearer $token" \
        "$SERVER_URL/api/$method" > $TEST_CURL_OUT

  if [ "$?" == "0" ] ; then
     httpStatus=$(grep "Http response status" $TEST_CURL_OUT | sed -e 's/^.*: //')
     if [ "$httpStatus" == "$expectedStatus" ] ; then
        echo "Success - expected http status: $httpStatus"
        numSuccess=$(($numSuccess + 1))
     else
        reportError "Test failed - expected http status: $expectedStatus not: $httpStatus"
        testFailed=true
     fi
     cat $TEST_CURL_OUT
     if [ "$JSON_VERBOSE" == "true" ] ; then
       echo "Json verbose response:"
        jq < $TEST_RESP_OUT
     else
        jq < $TEST_RESP_OUT > /dev/null
     fi
  else
     echo "Curl output:"
     echo "$TEST_CURL_OUT"
     reportError "Test failed response output: $(cat $TEST_RESP_OUT)"
  fi
}

testGetApi "version" "$USER_TOKEN"

testGetApi "get_compute_envs" "$USER_TOKEN"

testGetApi "get_users" "$USER_TOKEN" 401

testGetApi "get_users" "$ADMIN_TOKEN"

testGetApi "get_users" "$NOUSER_TOKEN"

testGetApi "get_users" "$ADMIN_READ_ONLY_TOKEN"

testGetApi "get_users" "$SUPER_ADMIN_TOKEN"

testGetApi "get_users" "$BAD_TOKEN" 401

if [ "$numErrors" == "0" ] ; then
  echo "All $numSuccess tests passed!"
else
  echo "Found: $numErrors failed and $numSuccess passed"
fi

exit $numErrors
