#!/bin/bash

source test-tokens.sh

numErrors=0

testApi()
{
   method=$1 
   params=$2
   token=$3
   expectedStatus=$4
   if [ "$expectedStatus" == "" ] ; then
     expectedStatus="200"
   fi

   paramsJson=''
   if [ "$params" != "" ] ; then
      paramsJson=", \"params\":$params"
   fi

  echo "=== Testing: $method with params: $paramsJson"

  TEST_RESP_OUT="/tmp/api-test-resp-out.$$"
  TEST_CURL_OUT="/tmp/api-test-curl-out.$$"

  curl  \
        --write-out "Http response status: %{http_code}\nResponse time: %{time_total}\n" \
        --output "$TEST_RESP_OUT" \
        --silent \
        -H "Content-Type: application/json" \
        -H "Authorization: Bearer $token" \
        -d "{\"method\":\"$method\" $paramsJson}" \
        "$SERVER_URL/api/$method" > $TEST_CURL_OUT

  if [ "$?" == "0" ] ; then
     echo "Curl returned success with json output"
     httpStatus=$(grep "Http response status" $TEST_CURL_OUT | sed -e 's/^.*: //')
     if [ "$httpStatus" == "$expectedStatus" ] ; then
        echo "Success"
     else
        echo "Test failed - expected http status: $expectedStatus not: $httpStatus"
        numErrors=$(($numErrors + 1))
     fi
     cat $TEST_CURL_OUT
     jq < $TEST_RESP_OUT
     echo -e "====\n\n"
  else
     echo "Curl output:"
     echo "$TEST_CURL_OUT"
     echo "Test failed response output: $(cat $TEST_RESP_OUT)"
     numErrors=$(($numErrors + 1))
  fi
  rm -f $TEST_RESP_OUT
  rm -f $TEST_CURL_OUT
  
}


testApi "get_session" ''  "$USER_TOKEN"

testApi "get_session" '{"fields": ["url", "id", "launch_parameters"]}' $USER_TOKEN
testApi "get_session" '{"fields": ["url", "id"]}' $USER_TOKEN
testApi "get_session" '{"user": "jvroom"}' $ADMIN_TOKEN
testApi "get_session" '{"user": "jvroom"}' $BAD_TOKEN 401
testApi "get_session" '{"user": "jvroom"}' $BAD_TOKEN 401

if [ "$numErrors" == "0" ] ; then
  echo "All tests passed!"
else
  echo "Found: $numErrors failed"
fi

exit $numErrors
