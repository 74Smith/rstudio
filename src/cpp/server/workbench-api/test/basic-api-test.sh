#!/bin/bash

#
# Uses curl to run some basic api tests. Run add-api-tokens.sh first.
#

source test-tokens.sh

numErrors=0
numSuccess=0

#CURL_VERBOSE=-v
CURL_VERBOSE=

recordError()
{
   echo "$1"
   numErrors=$(($numErrors + 1))
}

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
      paramsJson=", \"kwparams\":$params"
   fi

  echo "=== Testing: $method with params: $paramsJson"

  TEST_RESP_OUT="/tmp/api-test-resp-out.$$"
  TEST_CURL_OUT="/tmp/api-test-curl-out.$$"

  curl  $CURL_VERBOSE\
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
        echo "Found expected http status: $httpStatus"
        numSuccess=$(($numSuccess + 1))
     else
        recordError "Test failed - expected http status: $expectedStatus not: $httpStatus"
     fi
     cat $TEST_CURL_OUT
     jq < $TEST_RESP_OUT
     echo -e "====\n\n"

     if [ "$method" == "launch_session" ] ; then
        LAST_SESSION_ID=$(jq -r '.result.id' < $TEST_RESP_OUT)
        echo "Last session id: $LAST_SESSION_ID"
     fi
     if [ "$method" == "get_session" ] ; then
        ALL_SESSION_IDS=$(jq -r '.sessions[].id' < $TEST_RESP_OUT | tr '\n' ',' | sed 's/,$//' )
        echo "All session ids: $ALL_SESSION_IDS"
     fi
  else
     echo "Curl output:"
     echo "$TEST_CURL_OUT"
     recordError "Test failed response output: $(cat $TEST_RESP_OUT)"
  fi

  rm -f $TEST_RESP_OUT
  rm -f $TEST_CURL_OUT
}

stopAllSessions()
{
   testApi "get_session" ''  "$USER_TOKEN"
   if [ "$ALL_SESSION_IDS" != "" ] ; then
      echo "Stopping session: $ALL_SESSION_IDS"
      testApi "stop_session" "{\"session_ids\": \"$ALL_SESSION_IDS\"}" "$USER_TOKEN"
   fi
}

stopAllSessions

testApi "get_session" ''  "$USER_TOKEN"

testApi "get_session" '{"fields": ["url", "id", "launch_parameters"]}' $USER_TOKEN
testApi "get_session" '{"fields": ["url", "id"]}' $USER_TOKEN
testApi "get_session" "{\"user\": \"$SESSION_USER1\"}" $ADMIN_TOKEN
testApi "get_session" "{\"user\": \"$SESSION_USER1\"}" $BAD_TOKEN 401
testApi "get_session" "{\"user\": \"$SESSION_USER1\"}" $BAD_TOKEN 401

testApi "get_compute_envs" '' "$USER_TOKEN"
testApi "get_compute_envs" '' "$BAD_TOKEN" 401

# 401: invalid token can't launch
testApi "launch_session" "{\"launch_parameters\":{\"name\":\"API:Invalid RStudio Pro Session\",\"cluster\":\"Local\",\"placement_constraints\":[],\"resource_limits\":[],\"queues\":[],\"container_image\":\"\",\"default_image\":\"\",\"container_images\":[\"\"]},\"username\":\"${SESSION_USER1}\"}" "$BAD_TOKEN" 401

# 401: Needs to be super-admin to launch
testApi "launch_session" "{\"launch_parameters\":{\"name\":\"API:Invalid RStudio Pro Session\",\"cluster\":\"Local\",\"placement_constraints\":[],\"resource_limits\":[],\"queues\":[],\"container_image\":\"\",\"default_image\":\"\",\"container_images\":[\"\"]},\"username\":\"${SESSION_USER2}\"}" "$ADMIN_TOKEN" 401

# 401: username in request needs to match token
testApi "launch_session" "{\"launch_parameters\":{\"name\":\"API:Invalid RStudio Pro Session\",\"cluster\":\"Local\",\"placement_constraints\":[],\"resource_limits\":[],\"queues\":[],\"container_image\":\"\",\"default_image\":\"\",\"container_images\":[\"\"]},\"username\":\"${SESSION_USER2}\"}" "$USER_TOKEN" 401

# OK: super admin can launch for any user
testApi "launch_session" "{\"launch_parameters\":{\"name\":\"API:User RStudio Pro Session\",\"cluster\":\"Local\",\"placement_constraints\":[],\"resource_limits\":[],\"queues\":[],\"container_image\":\"\",\"default_image\":\"\",\"container_images\":[\"\"]},\"username\":\"${SESSION_USER1}\"}" "$SUPER_ADMIN_TOKEN" 

SESSION_ID1=$LAST_SESSION_ID

testApi "launch_session" "{\"launch_parameters\":{\"name\":\"API:User RStudio Pro Session\",\"cluster\":\"Local\",\"placement_constraints\":[],\"resource_limits\":[],\"queues\":[],\"container_image\":\"\",\"default_image\":\"\",\"container_images\":[\"\"]},\"username\":\"${SESSION_USER2}\"}" "$SUPER_ADMIN_TOKEN" 

SESSION_ID2=$LAST_SESSION_ID

testApi "get_session" ''  "$USER_TOKEN"

# OK
testApi "launch_session" "{\"launch_parameters\":{\"name\":\"API:User RStudio Pro Session\",\"cluster\":\"Local\",\"placement_constraints\":[],\"resource_limits\":[],\"queues\":[],\"container_image\":\"\",\"default_image\":\"\",\"container_images\":[\"\"]},\"username\":\"${SESSION_USER1}\"}" "$USER_TOKEN" 

SESSION_ID3=$LAST_SESSION_ID

testApi "get_session" ''  "$USER_TOKEN"

sleep 2

testApi "get_session" ''  "$USER_TOKEN"

testApi "stop_session" "{\"session_ids\": \"$LAST_SESSION_ID\"}" "$BAD_TOKEN" 401

testApi "stop_session" "{\"session_ids\": \"$SESSION_ID3\"}" "$USER_TOKEN"
testApi "stop_session" "{\"session_ids\": \"$SESSION_ID1\"}" "$ADMIN_TOKEN"
testApi "stop_session" "{\"session_ids\": \"$SESSION_ID2\"}" "$SUPER_ADMIN_TOKEN"

sleep 5

testApi "get_session" ''  "$USER_TOKEN"

if [ "$ALL_SESSION_IDS" != "" ] ; then
   echo "Found running sessions at end of test: $ALL_SESSION_IDS" 
fi

stopAllSessions

if [ "$numErrors" == "0" ] ; then
  echo "All $numSuccess tests passed!"
else
  echo "Found: $numErrors failed and $numSuccess passed"
fi

exit $numErrors
