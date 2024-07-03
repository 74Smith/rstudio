#!/bin/bash

#
# Uses curl to run api tests. Run add-api-tokens.sh first to set up 
# the api tokens
#

source test-tokens.sh

numErrors=0
numSuccess=0

#CURL_VERBOSE=-v
CURL_VERBOSE=
JSON_VERBOSE=false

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
   expectedSessionInfo=$5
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
     httpStatus=$(grep "Http response status" $TEST_CURL_OUT | sed -e 's/^.*: //')
     if [ "$httpStatus" == "$expectedStatus" ] ; then
        echo "Success - expected http status: $httpStatus"
        numSuccess=$(($numSuccess + 1))
     else
        recordError "Test failed - expected http status: $expectedStatus not: $httpStatus"
     fi
     cat $TEST_CURL_OUT
     if [ "$JSON_VERBOSE" == "true" ] ; then
        jq < $TEST_RESP_OUT
     fi
     if [ "$method" == "launch_session" ] ; then
        LAST_SESSION_ID=$(jq -r '.result.id' < $TEST_RESP_OUT)
        if [ "$LAST_SESSION_ID" != "" ] ; then
           echo "Started session id: $LAST_SESSION_ID"
        fi
     fi
     if [ "$method" == "get_session" ] ; then
        if [ "$expectedSessionInfo" != "" ] ; then
           echo "Expect: $expectedSessionInfo"
        fi
        ALL_SESSION_IDS=$(jq -r '.sessions[].id' < $TEST_RESP_OUT | tr '\n' ',' | sed 's/,$//' )
        if [ "$ALL_SESSION_IDS" == "" ] ; then
           echo "No sessions found"
        else
           echo "All session ids: $ALL_SESSION_IDS"
           ALL_SESSION_STATES=$(jq -r '.sessions[].activity_state' < $TEST_RESP_OUT | tr '\n' ',' | sed 's/,$//' )
           echo "All session states: $ALL_SESSION_STATES"
        fi
     fi
     echo -e "==== end $method \n\n"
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
   testApi "get_session" ''  "$USER_TOKEN" 200 "  ? clearing initial state by stopping any sessions"
   if [ "$ALL_SESSION_IDS" != "" ] ; then
      echo "Stopping session: $ALL_SESSION_IDS"
      testApi "stop_session" "{\"session_ids\": \"$ALL_SESSION_IDS\"}" "$USER_TOKEN"
      echo "Waiting 2 secs.."
      sleep 2
   fi
}

basicSessionTest()
{
   testApi "get_session" ''  "$USER_TOKEN" 200 "No sessions"

   testApi "get_compute_envs" '' "$USER_TOKEN"
   testApi "get_compute_envs" '' "$BAD_TOKEN" 401

   # 401: invalid token can't launch
   testApi "launch_session" "{\"launch_parameters\":{\"name\":\"API:Invalid RStudio Pro Session\",\"cluster\":\"Local\",\"placement_constraints\":[],\"resource_limits\":[],\"queues\":[],\"container_image\":\"\",\"default_image\":\"\",\"container_images\":[\"\"]},\"username\":\"${SESSION_USER1}\"}" "$BAD_TOKEN" 401

   # 401: Needs to be super-admin to launch
   testApi "launch_session" "{\"launch_parameters\":{\"name\":\"API:Invalid RStudio Pro Session\",\"cluster\":\"Local\",\"placement_constraints\":[],\"resource_limits\":[],\"queues\":[],\"container_image\":\"\",\"default_image\":\"\",\"container_images\":[\"\"]},\"username\":\"${SESSION_USER1}\"}" "$ADMIN_TOKEN" 401

   # 401: username in request needs to match token
   testApi "launch_session" "{\"launch_parameters\":{\"name\":\"API:Invalid RStudio Pro Session\",\"cluster\":\"Local\",\"placement_constraints\":[],\"resource_limits\":[],\"queues\":[],\"container_image\":\"\",\"default_image\":\"\",\"container_images\":[\"\"]},\"username\":\"${SESSION_USER2}\"}" "$USER_TOKEN" 401

   # OK: super admin can launch for any user
   testApi "launch_session" "{\"launch_parameters\":{\"name\":\"API:SA - user1 RStudio Pro Session\",\"cluster\":\"Local\",\"placement_constraints\":[],\"resource_limits\":[],\"queues\":[],\"container_image\":\"\",\"default_image\":\"\",\"container_images\":[\"\"]},\"username\":\"${SESSION_USER1}\"}" "$SUPER_ADMIN_TOKEN" 

   SESSION_ID1=$LAST_SESSION_ID

   # Ok: same as above 
   testApi "launch_session" "{\"launch_parameters\":{\"name\":\"API:SA - user1 #2 RStudio Pro Session\",\"cluster\":\"Local\",\"placement_constraints\":[],\"resource_limits\":[],\"queues\":[],\"container_image\":\"\",\"default_image\":\"\",\"container_images\":[\"\"]},\"username\":\"${SESSION_USER1}\"}" "$SUPER_ADMIN_TOKEN" 

   SESSION_ID2=$LAST_SESSION_ID

   testApi "get_session" ''  "$USER_TOKEN" 200 "Just launched from super-admin: $SESSION_ID1,$SESSION_ID2: pending, starting, running"

   # OK - user token launches for user
   testApi "launch_session" "{\"launch_parameters\":{\"name\":\"API:User RStudio Pro Session\",\"cluster\":\"Local\",\"placement_constraints\":[],\"resource_limits\":[],\"queues\":[],\"container_image\":\"\",\"default_image\":\"\",\"container_images\":[\"\"]},\"username\":\"${SESSION_USER1}\"}" "$USER_TOKEN" 

   SESSION_ID3=$LAST_SESSION_ID

   testApi "get_session" ''  "$USER_TOKEN" 200 "Just launched: $SESSION_ID1,$SESSION_ID2,$SESSION_ID3 pending, starting, running"

   sleep 2

   testApi "get_session" ''  "$USER_TOKEN" 200 "running: $SESSION_ID1,$SESSION_ID2,$SESSION_ID3"

   ## Tests with 3 running sessions for the same user

   testApi "get_session" '{"fields": ["url", "id", "launch_parameters"]}' $USER_TOKEN 200 "Only url, id, launch_parameters"
   testApi "get_session" '{"fields": ["url", "id"]}' $USER_TOKEN 200 "Only url and id"
   testApi "get_session" "{\"user\": \"$SESSION_USER1\"}" $ADMIN_TOKEN 200 "running: $SESSION_ID1,$SESSION_ID2,$SESSION_ID3"
   testApi "get_session" "{\"user\": \"$SESSION_USER1\"}" $BAD_TOKEN 401
   # mismatching user for get
   testApi "get_session" "{\"user\": \"$SESSION_USER2\"}" $USER_TOKEN 401

   ## Time to stop the running sessions

   # bad token
   testApi "stop_session" "{\"session_ids\": \"$LAST_SESSION_ID\"}" "$BAD_TOKEN" 401

   # stop 3 sessions with different tokens
   testApi "stop_session" "{\"session_ids\": \"$SESSION_ID3\"}" "$USER_TOKEN"
   testApi "stop_session" "{\"session_ids\": \"$SESSION_ID1\", \"user\": \"$SESSION_USER1\"}" "$ADMIN_TOKEN"
   testApi "stop_session" "{\"session_ids\": \"$SESSION_ID2\", \"user\": \"$SESSION_USER1\"}" "$SUPER_ADMIN_TOKEN"

   testApi "get_session" ''  "$USER_TOKEN" 200 "Just stopped 3 sessions - maybe still running or in a stopping state"

   sleep 5

   testApi "get_session" ''  "$USER_TOKEN" 200 "Expect no sessions"

   if [ "$ALL_SESSION_IDS" != "" ] ; then
      echo "Found running sessions at end of test: $ALL_SESSION_IDS" 
   fi
}

simpleGetTest()
{
   testApi "get_session" '{"include_jobs": true}'  "$USER_TOKEN" 200 "Includes any workbench jobs"
}

suspendSessionTest()
{
   echo -e "=== Begin suspendSessionTest\n\n"

   testApi "launch_session" "{\"launch_parameters\":{\"name\":\"API:User Suspend RStudio Pro Session\",\"cluster\":\"Local\",\"placement_constraints\":[],\"resource_limits\":[],\"queues\":[],\"container_image\":\"\",\"default_image\":\"\",\"container_images\":[\"\"]},\"username\":\"${SESSION_USER1}\"}" "$USER_TOKEN" 

   sleep 3

   testApi "get_session" ''  "$USER_TOKEN" 200 "Running: $LAST_SESSION_ID"

   testApi "stop_session" "{\"session_ids\": \"$LAST_SESSION_ID\", \"suspend\": true}" "$USER_TOKEN"

   testApi "get_session" ''  "$USER_TOKEN" 200 "Just suspended $LAST_SESSION_ID"

   sleep 3

   testApi "get_session" ''  "$USER_TOKEN" 200 "$LAST_SESSION_ID: suspended"

   # this removes the session from the sessions list
   testApi "stop_session" "{\"session_ids\": \"$LAST_SESSION_ID\"}" "$USER_TOKEN"

   echo -e "\n=== End suspendSessionTest\n\n"
}

forceQuitTest()
{
   echo -e "=== Begin forceQuitTests\n\n"
   testApi "launch_session" "{\"launch_parameters\":{\"name\":\"API:User ForceQuit RStudio Pro Session\",\"cluster\":\"Local\",\"placement_constraints\":[],\"resource_limits\":[],\"queues\":[],\"container_image\":\"\",\"default_image\":\"\",\"container_images\":[\"\"]},\"username\":\"${SESSION_USER1}\"}" "$USER_TOKEN" 

   sleep 3

   testApi "get_session" ''  "$USER_TOKEN" 200 "$LAST_SESSION_ID: running"

   testApi "stop_session" "{\"session_ids\": \"$LAST_SESSION_ID\", \"force_quit\": true}" "$USER_TOKEN"

   sleep 3

   testApi "get_session" ''  "$USER_TOKEN" 200 "no remaining sessions"
   echo -e "\n=== End forceQuitTests\n\n"
}

# Test running starts here:

stopAllSessions

basicSessionTest

suspendSessionTest

forceQuitTest

simpleGetTest

if [ "$numErrors" == "0" ] ; then
  echo "All $numSuccess tests passed!"
else
  echo "Found: $numErrors failed and $numSuccess passed"
fi

exit $numErrors
