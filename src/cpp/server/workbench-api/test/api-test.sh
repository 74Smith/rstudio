#!/bin/bash

#
# Uses curl, jq to run api tests. 
#
#  1. Run add-api-tokens.sh first to set up the api tokens
#  2. run this script with no arguments

# ===
# Manual config options - increase debug logging
# ===


#
# Customizable in test-tokens-local.sh:
# SESSION_USER1, SESSION_USER2, and these options:

# Override these in test-tokens-local.sh
CURL_EXTRA_ARGS=""
JSON_VERBOSE=false
TEST_VERBOSE=true
# TODO: ideally get this from the default cluster get_compute_envs, probably need other launch
# params like images and stuff
CLUSTER=Local
LAST_MOST_RECENT_TIME=""

# TODO:
# Assumes session node is on same machine running the test. Could put this into fuzzbucket/shared/common and ref
# reference it from /tmp/common
if [ ! -f "/tmp/JobTest.R" ] ; then
  cp JobTest.R /tmp
fi

# ===
# Test variable setup 
# ===

source test-tokens.sh

CURRENT_TEST=unset
numErrors=0
numSuccess=0


# ===
# function definition
# ===

reportError()
{
   echo "*** Error running test: $CURRENT_TEST $1"
   numErrors=$(($numErrors + 1))
}

reportSuccess()
{
   if [ "$TEST_VERBOSE" = "true" ] ; then
      echo "Success: $CURRENT_TEST $*"
   fi
   numSuccess=$(($numSuccess + 1))
}

testApi()
{
   local testFailed=false
   method=$1 
   params=$2
   token=$3
   expectedStatus=$4
   expectedInfo=$5
   if [ "$expectedStatus" == "" ] ; then
     expectedStatus="200"
   fi

   paramsJson=''
   if [ "$params" != "" ] ; then
      paramsJson=", \"kwparams\":$params"
   fi

  echo "--- Start api: $method with params: $paramsJson"

  TEST_RESP_OUT="/tmp/api-test-resp-out.$$"
  TEST_CURL_OUT="/tmp/api-test-curl-out.$$"

  curl  $CURL_EXTRA_ARGS \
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
        reportError "Test failed - expected http status: $expectedStatus not: $httpStatus"
        testFailed=true
     fi
     cat $TEST_CURL_OUT
     # non rpc responses
     if [ "$method" == "get_job_output" ] ; then
        cat $TEST_RESP_OUT
     elif [ "$method" == "get_audited_job_output" ] ; then
        cat $TEST_RESP_OUT
     # json rpc responses
     else
        if [ "$JSON_VERBOSE" == "true" ] ; then
          echo "Json verbose response:"
           jq < $TEST_RESP_OUT
        else
           jq < $TEST_RESP_OUT > /dev/null
        fi

        if [ $? != 0 ] ; then
           echo "Unexpected non-json result: $(cat $TEST_RESP_OUT)"
        fi
        API_ERROR=$(jq -r '.error' < $TEST_RESP_OUT)
	# JSON RPC errors expected for tests that return "bad request" errors.
        if [[ "$API_ERROR" != "null" && "$API_ERROR" != "" && "$expectedStatus" != "400" ]]; then
           reportError "JSON response rpc error: $API_ERROR"
        fi
     fi

     if [ "$method" == "launch_session" ] ; then
        LAST_SESSION_ID=$(jq -r '.result.id' < $TEST_RESP_OUT)
        if [ "$LAST_SESSION_ID" != "" ] ; then
           echo "Started session id: $LAST_SESSION_ID"
        fi
     fi
     if [ "$method" == "launch_job" ] ; then
        LAST_JOB_ID=$(jq -r '.result.job.id' < $TEST_RESP_OUT)
        if [ "$LAST_JOB_ID" != "" ] ; then
           echo "Started job id: $LAST_JOB_ID"
        fi
     fi
     if [ "$method" == "launch_audited_job" ] ; then
        LAST_AUDITED_JOB_ID=$(jq -r '.result.audited_job.id' < $TEST_RESP_OUT)
        if [ "$LAST_AUDITED_JOB_ID" != "" ] ; then
           echo "Started job id: $LAST_AUDITED_JOB_ID"
        fi
     fi
     if [ "$method" == "get_session" ] ; then
        ALL_SESSION_IDS=$(jq -r '.result.sessions[].id' < $TEST_RESP_OUT | tr '\n' ',' | sed 's/,$//' )
        ALL_SESSION_STATES=$(jq -r '.result.sessions[].activity_state' < $TEST_RESP_OUT | tr '\n' ',' | sed 's/,$//' )
        LAST_MOST_RECENT_TIME=$(jq -r '.result.timestamp' < $TEST_RESP_OUT)
        # Cull out Finished jobs because they only expire
        if grep '"jobs":' $TEST_RESP_OUT > /dev/null ; then
           ACTIVE_JOB_IDS=$(jq -r '.result.jobs[] | select(.status != "Finished") | .id' < $TEST_RESP_OUT | tr '\n' ',' | sed 's/,$//' )
           ACTIVE_JOB_STATES=$(jq -r '.result.jobs[] | select(.status != "Finished") | .status' < $TEST_RESP_OUT | tr '\n' ',' | sed 's/,$//' )
        else
           ACTIVE_JOB_IDS=""
           ACTIVE_JOB_STATES=""
        fi
        local matched=false
        if [ "$expectedInfo" == "None" ] ; then
           if [ "$ALL_SESSION_IDS" == "" ] ; then
              if [ "$testFailed" == "false" ] ; then
                 reportSuccess "Found no sessions as expected"
                 matched=true
              fi
           else
              reportError "Found $ALL_SESSION_IDS when expecting none"
           fi
        elif [ "$expectedInfo" != "" ] ; then
           echo "Expect: $expectedInfo"
        fi
        if [ "$matched" != "true" ] ; then
           if [ "$ALL_SESSION_IDS" == "" ] ; then
              echo "No sessions found"
           else
              echo "All session ids: $ALL_SESSION_IDS"
              echo "All session states: $ALL_SESSION_STATES"
           fi
           if [ "$ACTIVE_JOB_IDS" == "" ] ; then
              echo "No active jobs found"
           else
              echo "Active job ids: $ACTIVE_JOB_IDS"
              echo "Active job states: $ACTIVE_JOB_STATES"
           fi
         fi
     fi
     echo -e "--- end api $method \n"
  else
     echo "Curl output:"
     echo "$TEST_CURL_OUT"
     reportError "Test failed response output: $(cat $TEST_RESP_OUT)"
  fi

  rm -f $TEST_RESP_OUT
  rm -f $TEST_CURL_OUT
}

stopAllSessions()
{
   CURRENT_TEST=stopAllSessions

   testApi "get_session" ''  "$USER_TOKEN" 200 "  ? clearing initial state by stopping any sessions"
   if [ "$ALL_SESSION_IDS" != "" ] ; then
      echo "Stopping session: $ALL_SESSION_IDS"
      testApi "stop_session" "{\"session_ids\": \"$ALL_SESSION_IDS\"}" "$USER_TOKEN"
      echo "Waiting 2 secs.."
      sleep 2
   fi
}

basicRSessionTest()
{
   CURRENT_TEST=basicRSessionTest

   echo -e "\n=== Start basicRSessionTest\n\n"

   testApi "get_session" "{\"include_projects\": true, \"include_jobs\": true}"  "$USER_TOKEN" 200 "None"

   testApi "get_compute_envs" '' "$USER_TOKEN"
   testApi "get_compute_envs" '' "$BAD_TOKEN" 401

   testApi "get_compute_envs" '' "$NOUSER_TOKEN" 401

   testApi "get_compute_envs" "{\"user\":\"${SESSION_USER1}\"}" "$USER_TOKEN" 200
   testApi "get_compute_envs" "{\"user\":\"${SESSION_USER2}\"}" "$USER_TOKEN" 401
   testApi "get_compute_envs" "{\"user\":\"${SESSION_USER2}\"}" "$ADMIN_TOKEN" 200
   testApi "get_compute_envs" "{\"user\":\"${SESSION_USER1}\"}" "$SUPER_ADMIN_TOKEN" 200
   testApi "get_compute_envs" "{\"user\":\"${SESSION_USER2}\"}" "$SUPER_ADMIN_TOKEN" 200

   # 401: invalid token can't launch
   testApi "launch_session" "{\"workbench\":\"RStudio\", \"launch_parameters\":{\"name\":\"API:Invalid RStudio\",\"cluster\":\"${CLUSTER}\",\"placement_constraints\":[],\"resource_limits\":[],\"queues\":[],\"container_image\":\"\",\"default_image\":\"\",\"container_images\":[\"\"]},\"username\":\"${SESSION_USER1}\"}" "$BAD_TOKEN" 401

   # 401: Needs to be super-admin to launch
   testApi "launch_session" "{\"workbench\":\"RStudio\", \"launch_parameters\":{\"name\":\"API:Invalid RStudio\",\"cluster\":\"${CLUSTER}\",\"placement_constraints\":[],\"resource_limits\":[],\"queues\":[],\"container_image\":\"\",\"default_image\":\"\",\"container_images\":[\"\"]},\"username\":\"${SESSION_USER1}\"}" "$ADMIN_TOKEN" 401

   # 401: username in request needs to match token
   testApi "launch_session" "{\"workbench\":\"RStudio\", \"launch_parameters\":{\"name\":\"API:Invalid RStudio\",\"cluster\":\"${CLUSTER}\",\"placement_constraints\":[],\"resource_limits\":[],\"queues\":[],\"container_image\":\"\",\"default_image\":\"\",\"container_images\":[\"\"]},\"username\":\"${SESSION_USER2}\"}" "$USER_TOKEN" 401

   # OK: super admin can launch for any user
   testApi "launch_session" "{\"workbench\":\"RStudio\", \"launch_parameters\":{\"name\":\"API:SA - user1 RStudio\",\"cluster\":\"${CLUSTER}\",\"placement_constraints\":[],\"resource_limits\":[],\"queues\":[],\"container_image\":\"\",\"default_image\":\"\",\"container_images\":[\"\"]},\"username\":\"${SESSION_USER1}\"}" "$SUPER_ADMIN_TOKEN" 

   SESSION_ID1=$LAST_SESSION_ID

   # Ok: same as above 
   testApi "launch_session" "{\"workbench\":\"RStudio\", \"launch_parameters\":{\"name\":\"API:SA - user1 #2 RStudio\",\"cluster\":\"${CLUSTER}\",\"placement_constraints\":[],\"resource_limits\":[],\"queues\":[],\"container_image\":\"\",\"default_image\":\"\",\"container_images\":[\"\"]},\"username\":\"${SESSION_USER1}\"}" "$SUPER_ADMIN_TOKEN" 

   SESSION_ID2=$LAST_SESSION_ID

   testApi "get_session" "{\"include_projects\": true, \"include_jobs\": true, \"timestamp\": $LAST_MOST_RECENT_TIME}"  "$USER_TOKEN" 200 "Just launched from super-admin: $SESSION_ID1,$SESSION_ID2: pending, starting, running"
   echo "After get_session with wait for change"

   # OK - user token launches for user
   testApi "launch_session" "{\"workbench\":\"RStudio\", \"launch_parameters\":{\"name\":\"API:User RStudio\",\"cluster\":\"${CLUSTER}\",\"placement_constraints\":[],\"resource_limits\":[],\"queues\":[],\"container_image\":\"\",\"default_image\":\"\",\"container_images\":[\"\"]},\"username\":\"${SESSION_USER1}\"}" "$USER_TOKEN" 

   SESSION_ID3=$LAST_SESSION_ID

   echo "Before get_session with wait for change"
   date
   testApi "get_session" "{\"include_projects\": true, \"include_jobs\": true, \"timestamp\": $LAST_MOST_RECENT_TIME}"  "$USER_TOKEN" 200 "Just launched: $SESSION_ID1,$SESSION_ID2,$SESSION_ID3 pending, starting, running"
   date
   echo "After get_session with wait for change"

   testApi "get_session" ''  "$USER_TOKEN" 200 "running: $SESSION_ID1,$SESSION_ID2,$SESSION_ID3"

   testApi "get_session" "{\"session_id\": \"$SESSION_ID1\"}"  "$USER_TOKEN" 200 "running: $SESSION_ID1"

   testApi "get_session" "{\"session_id\": \"$SESSION_ID2\"}"  "$USER_TOKEN" 200 "running: $SESSION_ID2"

   ## Tests with 3 running sessions for the same user

   testApi "get_session" '{"fields": ["url", "id", "activity_state", "launch_parameters"]}' $USER_TOKEN 200 "Only url, id, activity_state, launch_parameters"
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

   testApi "get_session" ''  "$USER_TOKEN" 200 "Just stopped 3 sessions - destroy_pending or other stopping state"

   sleep 5

   testApi "get_session" ''  "$USER_TOKEN" 200 "None"

   if [ "$ALL_SESSION_IDS" != "" ] ; then
      echo "Found running sessions at end of test: $ALL_SESSION_IDS" 
   fi

   #echo "Run a get_session that should wait for around 30 seconds"
   #testApi "get_session" "{\"include_projects\": true, \"include_jobs\": true, \"timestamp\": $LAST_MOST_RECENT_TIME}"  "$USER_TOKEN" 200 "None"

   echo -e "\n=== End basicRSessionTest\n\n"
}

startStopResume()
{
   CURRENT_TEST=startStopResume

   echo -e "\n=== Start startStopResume\n\n"

   testApi "launch_session" "{\"workbench\":\"RStudio\", \"name\": \"My RStudio Session\", \"username\":\"${SESSION_USER1}\", \"launch_parameters\":{\"name\":\"launch_disp_i2SA2\",\"cluster\":\"${CLUSTER}\",\"placement_constraints\":[],\"resource_limits\":[],\"queues\":[],\"container_image\":\"\",\"default_image\":\"\",\"container_images\":[\"\"]},\"username\":\"${SESSION_USER1}\"}" "$USER_TOKEN" 200

   testApi "get_session" "{\"include_projects\": true, \"include_jobs\": true, \"timestamp\": $LAST_MOST_RECENT_TIME}"  "$USER_TOKEN" 200 "Just launched: $LAST_SESSION_ID"

   echo "Waiting for $LAST_SESSION_ID session to start...."
   sleep 3

   echo "Suspending session: $LAST_SESSION_ID  ..."
   testApi "stop_session" "{\"session_ids\": \"$LAST_SESSION_ID\", \"suspend\": true}" "$USER_TOKEN" 200

   echo "Waiting for session to suspend..."
   sleep 10

   testApi "resume_session" "{\"session_id\": \"$LAST_SESSION_ID\", \"username\":\"${SESSION_USER1}\", \"launch_parameters\":{\"name\":\"resume_disp_pXsfn_1\",\"cluster\":\"${CLUSTER}\",\"placement_constraints\":[],\"resource_limits\":[],\"queues\":[]}}" $USER_TOKEN

   echo "Waiting for session resume..."
   # echo weird error with 3 here
   sleep 10

   testApi "stop_session" "{\"session_ids\": \"$LAST_SESSION_ID\"}" "$USER_TOKEN" 200
   echo -e "\n=== End startStopResume\n\n"

   sleep 3
}

startStopResumeProjectId()
{
   CURRENT_TEST=startStopResumeProjectId

   echo -e "\n=== Start startStopResumeProjectId\n\n"

   testApi "launch_session" "{\"workbench\":\"RStudio\", \"name\": \"My RStudio Session\", \"username\":\"${SESSION_USER1}\", \"project_id\": \"$TEST_PROJECT_ID\", \"launch_parameters\":{\"name\":\"launch_disp_i2SA2\",\"cluster\":\"${CLUSTER}\",\"placement_constraints\":[],\"resource_limits\":[],\"queues\":[],\"container_image\":\"\",\"default_image\":\"\",\"container_images\":[\"\"]},\"username\":\"${SESSION_USER1}\"}" "$USER_TOKEN" 200

   echo "Waiting for $LAST_SESSION_ID session to start...."
   sleep 3

   echo "Suspending session: $LAST_SESSION_ID  ..."
   testApi "stop_session" "{\"session_ids\": \"$LAST_SESSION_ID\", \"suspend\": true}" "$USER_TOKEN" 200

   echo "Waiting for session to suspend..."
   sleep 10

   testApi "resume_session" "{\"session_id\": \"$LAST_SESSION_ID\", \"username\":\"${SESSION_USER1}\", \"launch_parameters\":{\"name\":\"resume_disp_pXsfn_2\",\"cluster\":\"${CLUSTER}\",\"placement_constraints\":[],\"resource_limits\":[],\"queues\":[]}}" $USER_TOKEN

   echo "Waiting for session resume..."
   sleep 10

   testApi "stop_session" "{\"session_ids\": \"$LAST_SESSION_ID\"}" "$USER_TOKEN" 200
   echo -e "\n=== End startStopResumeProjectId\n\n"

   sleep 3
}

startStopResumeProject()
{
   CURRENT_TEST=startStopResumeProject

   echo -e "\n=== Start startStopResumeProject\n\n"

   testApi "launch_session" "{\"workbench\":\"RStudio\", \"name\": \"My RStudio Session\", \"username\":\"${SESSION_USER1}\", \"project_id\": \"$TEST_PROJECT_ID\", \"working_directory\":\"$TEST_PROJECT_DIR\", \"launch_parameters\":{\"name\":\"launch_disp_i2SA2\",\"cluster\":\"${CLUSTER}\",\"placement_constraints\":[],\"resource_limits\":[],\"queues\":[],\"container_image\":\"\",\"default_image\":\"\",\"container_images\":[\"\"]},\"username\":\"${SESSION_USER1}\"}" "$USER_TOKEN" 200

   echo "Waiting for $LAST_SESSION_ID session to start...."
   sleep 3

   echo "Suspending session: $LAST_SESSION_ID  ..."
   testApi "stop_session" "{\"session_ids\": \"$LAST_SESSION_ID\", \"suspend\": true}" "$USER_TOKEN" 200

   echo "Waiting for session to suspend..."
   sleep 10

   testApi "resume_session" "{\"session_id\": \"$LAST_SESSION_ID\", \"username\":\"${SESSION_USER1}\", \"launch_parameters\":{\"name\":\"resume_disp_pXsfn_3\",\"cluster\":\"${CLUSTER}\",\"placement_constraints\":[],\"resource_limits\":[],\"queues\":[]}}" $USER_TOKEN

   echo "Waiting for session resume..."
   sleep 10

   testApi "stop_session" "{\"session_ids\": \"$LAST_SESSION_ID\"}" "$USER_TOKEN" 200
   echo -e "\n=== End startStopResumeProject\n\n"
}

basicVSCodeSessionTest()
{
   CURRENT_TEST=basicVSCodeSessionTest

   echo -e "\n=== Start basicVSCodeSessionTest\n\n"

   # OK: super admin can launch for any user
   testApi "launch_session" "{\"workbench\": \"VS Code\", \"launch_parameters\":{\"name\":\"API:SA - user1 VSCode\",\"cluster\":\"${CLUSTER}\",\"placement_constraints\":[],\"resource_limits\":[],\"queues\":[],\"container_image\":\"\",\"default_image\":\"\",\"container_images\":[\"\"]},\"username\":\"${SESSION_USER1}\"}" "$SUPER_ADMIN_TOKEN" 

   SESSION_ID1=$LAST_SESSION_ID

   # Ok: same as above 
   testApi "launch_session" "{\"workbench\": \"VS Code\", \"launch_parameters\":{\"name\":\"API:SA - user1 #2 RStudio\",\"cluster\":\"${CLUSTER}\",\"placement_constraints\":[],\"resource_limits\":[],\"queues\":[],\"container_image\":\"\",\"default_image\":\"\",\"container_images\":[\"\"]},\"username\":\"${SESSION_USER1}\"}" "$SUPER_ADMIN_TOKEN" 

   SESSION_ID2=$LAST_SESSION_ID

   testApi "get_session" ''  "$USER_TOKEN" 200 "Just launched from super-admin: $SESSION_ID1,$SESSION_ID2: pending, starting, running"

   # OK - user token launches for user
   testApi "launch_session" "{\"workbench\": \"VS Code\", \"launch_parameters\":{\"name\":\"API:User RStudio\",\"cluster\":\"${CLUSTER}\",\"placement_constraints\":[],\"resource_limits\":[],\"queues\":[],\"container_image\":\"\",\"default_image\":\"\",\"container_images\":[\"\"]},\"username\":\"${SESSION_USER1}\"}" "$USER_TOKEN" 

   SESSION_ID3=$LAST_SESSION_ID

   testApi "get_session" ''  "$USER_TOKEN" 200 "Just launched: $SESSION_ID1,$SESSION_ID2,$SESSION_ID3 pending, starting, running"

   sleep 3

   testApi "get_session" ''  "$USER_TOKEN" 200 "running: $SESSION_ID1,$SESSION_ID2,$SESSION_ID3"

   sleep 3

   # stop 3 sessions with different tokens
   testApi "stop_session" "{\"session_ids\": \"$SESSION_ID3\"}" "$USER_TOKEN"
   testApi "stop_session" "{\"session_ids\": \"$SESSION_ID1\", \"user\": \"$SESSION_USER1\"}" "$ADMIN_TOKEN"
   testApi "stop_session" "{\"session_ids\": \"$SESSION_ID2\", \"user\": \"$SESSION_USER1\"}" "$SUPER_ADMIN_TOKEN"

   testApi "get_session" ''  "$USER_TOKEN" 200 "Just stopped 3 sessions - destroy_pending or other stopping state"

   #sleep 3

   #testApi "get_session" ''  "$USER_TOKEN" 200 "None"

   if [ "$ALL_SESSION_IDS" != "" ] ; then
      echo "Found running sessions at end of test: $ALL_SESSION_IDS" 
   fi

   echo -e "\n=== End basicVSCodeSessionTest\n\n"
}

basicPositronSessionTest()
{
   CURRENT_TEST=basicPositronSessionTest

   echo -e "\n=== Start basicPositronSessionTest\n\n"

   # OK: super admin can launch for any user
   testApi "launch_session" "{\"workbench\": \"Positron\", \"launch_parameters\":{\"name\":\"API:SA - user1 VSCode\",\"cluster\":\"${CLUSTER}\",\"placement_constraints\":[],\"resource_limits\":[],\"queues\":[],\"container_image\":\"\",\"default_image\":\"\",\"container_images\":[\"\"]},\"username\":\"${SESSION_USER1}\"}" "$SUPER_ADMIN_TOKEN" 

   SESSION_ID1=$LAST_SESSION_ID

   # Ok: same as above 
   testApi "launch_session" "{\"workbench\": \"Positron\", \"launch_parameters\":{\"name\":\"API:SA - user1 #2 RStudio\",\"cluster\":\"${CLUSTER}\",\"placement_constraints\":[],\"resource_limits\":[],\"queues\":[],\"container_image\":\"\",\"default_image\":\"\",\"container_images\":[\"\"]},\"username\":\"${SESSION_USER1}\"}" "$SUPER_ADMIN_TOKEN" 

   SESSION_ID2=$LAST_SESSION_ID

   testApi "get_session" ''  "$USER_TOKEN" 200 "Just launched from super-admin: $SESSION_ID1,$SESSION_ID2: pending, starting, running"

   # OK - user token launches for user
   testApi "launch_session" "{\"workbench\": \"Positron\", \"launch_parameters\":{\"name\":\"API:User RStudio\",\"cluster\":\"${CLUSTER}\",\"placement_constraints\":[],\"resource_limits\":[],\"queues\":[],\"container_image\":\"\",\"default_image\":\"\",\"container_images\":[\"\"]},\"username\":\"${SESSION_USER1}\"}" "$USER_TOKEN" 

   SESSION_ID3=$LAST_SESSION_ID

   testApi "get_session" ''  "$USER_TOKEN" 200 "Just launched: $SESSION_ID1,$SESSION_ID2,$SESSION_ID3 pending, starting, running"

   sleep 3

   testApi "get_session" ''  "$USER_TOKEN" 200 "running: $SESSION_ID1,$SESSION_ID2,$SESSION_ID3"

   sleep 3

   # stop 3 sessions with different tokens
   testApi "stop_session" "{\"session_ids\": \"$SESSION_ID3\"}" "$USER_TOKEN"
   testApi "stop_session" "{\"session_ids\": \"$SESSION_ID1\", \"user\": \"$SESSION_USER1\"}" "$ADMIN_TOKEN"
   testApi "stop_session" "{\"session_ids\": \"$SESSION_ID2\", \"user\": \"$SESSION_USER1\"}" "$SUPER_ADMIN_TOKEN"

   testApi "get_session" ''  "$USER_TOKEN" 200 "Just stopped 3 sessions - destroy_pending or other stopping state"

   #sleep 3

   testApi "get_session" ''  "$USER_TOKEN" 200 "None"

   if [ "$ALL_SESSION_IDS" != "" ] ; then
      echo "Found running sessions at end of test: $ALL_SESSION_IDS" 
   fi

   echo -e "\n=== End basicPositronSessionTest\n\n"
}

projectVSCodeSessionTest()
{
   CURRENT_TEST=projectVSCodeSessionTest

   echo -e "\n=== Start projectVSCodeSessionTest\n\n"

   testApi "launch_session" "{\"workbench\": \"VS Code\", \"working_directory\":\"$TEST_PROJECT_DIR\", \"launch_parameters\":{\"name\":\"API:SA - user1 VSCode\",\"cluster\":\"${CLUSTER}\",\"placement_constraints\":[],\"resource_limits\":[],\"queues\":[],\"container_image\":\"\",\"default_image\":\"\",\"container_images\":[\"\"]},\"username\":\"${SESSION_USER1}\"}" "$USER_TOKEN" 

   SESSION_ID1=$LAST_SESSION_ID

   sleep 3

   testApi "stop_session" "{\"session_ids\": \"$SESSION_ID1\", \"user\": \"$SESSION_USER1\"}" "$USER_TOKEN"

   echo -e "\n=== End projectVSCodeSessionTest\n\n"
}

basicJupyterSessionTest()
{
   CURRENT_TEST=basicJupyterSessionTest

   echo -e "\n=== Start basicJupyterSessionTest\n\n"

   # OK: super admin can launch for any user
   testApi "launch_session" "{\"workbench\": \"JupyterLab\", \"launch_parameters\":{\"name\":\"API:SA - user1 JPY\",\"cluster\":\"${CLUSTER}\",\"placement_constraints\":[],\"resource_limits\":[],\"queues\":[],\"container_image\":\"\",\"default_image\":\"\",\"container_images\":[\"\"]},\"username\":\"${SESSION_USER1}\"}" "$SUPER_ADMIN_TOKEN" 

   SESSION_ID1=$LAST_SESSION_ID

   # Ok: same as above 
   testApi "launch_session" "{\"workbench\": \"JupyterLab\", \"launch_parameters\":{\"name\":\"API:SA - user1 #2 JPY\",\"cluster\":\"${CLUSTER}\",\"placement_constraints\":[],\"resource_limits\":[],\"queues\":[],\"container_image\":\"\",\"default_image\":\"\",\"container_images\":[\"\"]},\"username\":\"${SESSION_USER1}\"}" "$SUPER_ADMIN_TOKEN" 

   SESSION_ID2=$LAST_SESSION_ID

   testApi "get_session" ''  "$USER_TOKEN" 200 "Just launched from super-admin: $SESSION_ID1,$SESSION_ID2: pending, starting, running"

   # OK - user token launches for user
   testApi "launch_session" "{\"workbench\": \"JupyterLab\", \"launch_parameters\":{\"name\":\"API:User RStudio\",\"cluster\":\"${CLUSTER}\",\"placement_constraints\":[],\"resource_limits\":[],\"queues\":[],\"container_image\":\"\",\"default_image\":\"\",\"container_images\":[\"\"]},\"username\":\"${SESSION_USER1}\"}" "$USER_TOKEN" 

   SESSION_ID3=$LAST_SESSION_ID

   testApi "get_session" ''  "$USER_TOKEN" 200 "Just launched: $SESSION_ID1,$SESSION_ID2,$SESSION_ID3 pending, starting, running"

   sleep 3

   testApi "get_session" ''  "$USER_TOKEN" 200 "running: $SESSION_ID1,$SESSION_ID2,$SESSION_ID3"

   sleep 3

   # stop 3 sessions with different tokens
   testApi "stop_session" "{\"session_ids\": \"$SESSION_ID3\"}" "$USER_TOKEN"
   testApi "stop_session" "{\"session_ids\": \"$SESSION_ID1\", \"user\": \"$SESSION_USER1\"}" "$ADMIN_TOKEN"
   testApi "stop_session" "{\"session_ids\": \"$SESSION_ID2\", \"user\": \"$SESSION_USER1\"}" "$SUPER_ADMIN_TOKEN"

   testApi "get_session" ''  "$USER_TOKEN" 200 "Just stopped 3 jupyter sessions - destroy_pending or other stopping state"

   sleep 3

   testApi "get_session" ''  "$USER_TOKEN" 200 "None"

   if [ "$ALL_SESSION_IDS" != "" ] ; then
      echo "Found running sessions at end of basic jupyter test: $ALL_SESSION_IDS" 
   fi

   echo -e "\n=== End basicJupyterSessionTest\n\n"
}

simpleGetTest()
{
   CURRENT_TEST=simpleGetTest
   echo -e "=== Begin simpleGetTest\n\n"

   testApi "get_session" '{"include_jobs": true}'  "$USER_TOKEN" 200 "Includes any workbench jobs"

   echo -e "\n=== End simpleGetTest\n\n"
}

suspendSessionTest()
{
   CURRENT_TEST=suspendSessionTest

   echo -e "=== Begin suspendSessionTest\n\n"

   testApi "launch_session" "{\"workbench\":\"RStudio\", \"project_id\":\"$TEST_PROJECT_ID\", \"working_directory\":\"$TEST_PROJECT_DIR\", \"launch_parameters\":{\"name\":\"API:User Suspend RStudio Pro Session\",\"cluster\":\"${CLUSTER}\",\"placement_constraints\":[],\"resource_limits\":[],\"queues\":[],\"container_image\":\"\",\"default_image\":\"\",\"container_images\":[\"\"]},\"username\":\"${SESSION_USER1}\"}" "$USER_TOKEN" 

   sleep 3

   testApi "get_session" ''  "$USER_TOKEN" 200 "Running: $LAST_SESSION_ID"

   testApi "stop_session" "{\"session_ids\": \"$LAST_SESSION_ID\", \"suspend\": true}" "$USER_TOKEN"

   testApi "get_session" ''  "$USER_TOKEN" 200 "Just suspended $LAST_SESSION_ID"

   sleep 3

   testApi "get_session" ''  "$USER_TOKEN" 200 "$LAST_SESSION_ID: suspended"

   echo "Waiting to resume session"

   sleep 2

   testApi "resume_session" "{\"session_id\": \"$LAST_SESSION_ID\", \"username\":\"${SESSION_USER1}\", \"launch_parameters\":{\"name\":\"Resumed session name\",\"cluster\":\"${CLUSTER}\",\"placement_constraints\":[],\"resource_limits\":[],\"queues\":[]}}" $USER_TOKEN

   testApi "get_session" ''  "$USER_TOKEN" 200 "$LAST_SESSION_ID: resuming"
  
   sleep 3

   testApi "get_session" ''  "$USER_TOKEN" 200 "$LAST_SESSION_ID: running"

   sleep 3

   # this removes the session from the sessions list
   testApi "stop_session" "{\"session_ids\": \"$LAST_SESSION_ID\"}" "$USER_TOKEN"

   echo -e "\n=== End suspendSessionTest\n\n"
}

forceQuitTest()
{
   CURRENT_TEST=forceQuitTest

   echo -e "=== Begin forceQuitTests\n\n"
   testApi "launch_session" "{\"workbench\":\"RStudio\", \"launch_parameters\":{\"name\":\"API:User ForceQuit RStudio Pro Session\",\"cluster\":\"${CLUSTER}\",\"placement_constraints\":[],\"resource_limits\":[],\"queues\":[],\"container_image\":\"\",\"default_image\":\"\",\"container_images\":[\"\"]},\"username\":\"${SESSION_USER1}\"}" "$USER_TOKEN" 

   sleep 3

   testApi "get_session" ''  "$USER_TOKEN" 200 "$LAST_SESSION_ID: running"

   testApi "stop_session" "{\"session_ids\": \"$LAST_SESSION_ID\", \"force_quit\": true}" "$USER_TOKEN"

   sleep 3

   testApi "get_session" ''  "$USER_TOKEN" 200 "no remaining sessions"
   echo -e "\n=== End forceQuitTests\n\n"
}

pwbJobsStartOutput()
{
   CURRENT_TEST=pwbJobsStartOutput

   # Fails: No cluster parameter - ideally error says that cluster is missing
   testApi "launch_job" "{\"job\":{\"NOT_cluster\":\"${CLUSTER}\", \"name\":\"JobTest\", \"exe\":\"/bin/bash\", \"args\":[\"-c\",\"R -f /tmp/JobTest.R\"]}}" $USER_TOKEN 400

   # Fails: no exe param
   testApi "launch_job" "{\"job\":{\"cluster\":\"${CLUSTER}\", \"name\":\"JobTest\", \"NOT_exe\":\"/bin/bash\", \"args\":[\"-c\",\"R -f /tmp/JobTest.R\"]}}" $USER_TOKEN 400

   # Fails: job doesn't parse due to config being an object, not an array
   testApi "launch_job" "{\"job\":{\"cluster\":\"${CLUSTER}\", \"name\":\"JobTest\", \"exe\":\"/bin/bash\", \"args\":[\"-c\",\"R -f /tmp/JobTest.R\"], \"config\":{\"encryptedPassword\": \"xxx\"}}}" $USER_TOKEN 400

   testApi "launch_job" "{\"job\":{\"cluster\":\"${CLUSTER}\", \"name\":\"JobTest\", \"exe\":\"/bin/bash\", \"args\":[\"-c\",\"R -f /tmp/JobTest.R\"], \"config\":[{\"name\":\"encryptedPassword\", \"value\":\"xxx\"}, {\"name\":\"pamProfile\", \"value\":\"rstudio-session\"}]}}" $USER_TOKEN 400

   # This is the launch_job api with minimal args. The one in StartStop has the set of args that are used by the homepage.
   #testApi "launch_job" "{\"job\":{\"cluster\":\"${CLUSTER}\", \"name\":\"JobTest\", \"exe\":\"/bin/bash\", \"args\":[\"-c\",\"R -f /tmp/JobTest.R\"], \"environment\":[{\"name\":\"HOME\", \"value\":\"/home/jvroom\"}]}}" $USER_TOKEN 200
   testApi "launch_job" "{\"job\":{\"cluster\":\"${CLUSTER}\", \"name\":\"JobTest\", \"exe\":\"/bin/bash\", \"args\":[\"-c\",\"R -f /tmp/JobTest.R\"]}}" $USER_TOKEN 200

   testApi "get_session" '{"include_jobs": true}'  "$USER_TOKEN" 200 "Just launched workbench job"

   echo "Launched job: $LAST_JOB_ID"
   testApi "get_session" '{"include_jobs": true}'  "$USER_TOKEN" 200 "job:$LAST_JOB_ID:Running"

   # will block until the job finishes so stop job will fail always if done after so test these separately
   testApi "get_job_output" "{\"job_id\": \"$LAST_JOB_ID\"}" $USER_TOKEN 200

   sleep 1 

   testApi "get_session" '{"include_jobs": true}'  "$USER_TOKEN" 200 "None"
}

pwbAuditedJobsStartOutput()
{
   CURRENT_TEST=pwbAuditedJobsStartOutput

   testApi "launch_audited_job" "{\"audited_job\":{\"cluster\":\"${CLUSTER}\", \"name\":\"JobTest\", \"exe\":\"/bin/bash\", \"args\":[\"-c\",\"R -f /tmp/JobTest.R\"]}}" $USER_TOKEN 200

   testApi "get_session" '{"include_jobs": true}'  "$USER_TOKEN" 200 "Just launched workbench job"

   echo "Launched audited job with id: $LAST_AUDITED_JOB_ID"
   testApi "get_session" '{"include_jobs": true}'  "$USER_TOKEN" 200 "job:$LAST_AUDITED_JOB_ID:Running"

   # will block until the job finishes so stop job will fail always if done after so test these separately
   testApi "get_audited_job_output" "{\"audited_job_id\": \"$LAST_AUDITED_JOB_ID\"}" $USER_TOKEN 200
 
   echo "Job is now stopped: $LAST_AUDITED_JOB_ID"

   testApi "get_session" '{"include_jobs": true}'  "$USER_TOKEN" 200 "None"
}

pwbAuditedJobsStartStop()
{
   CURRENT_TEST=pwbAuditedJobsStartStop

   testApi "launch_audited_job" "{\"audited_job\":{\"cluster\":\"${CLUSTER}\", \"name\":\"JobTest\", \"exe\":\"/bin/bash\", \"args\":[\"-c\",\"R -f /tmp/JobTest.R\"]}}" $USER_TOKEN 200

   testApi "get_session" '{"include_jobs": true}'  "$USER_TOKEN" 200 "Just launched audited job"

   echo "Launched audited job with id: $LAST_AUDITED_JOB_ID"
   testApi "get_session" '{"include_jobs": true}'  "$USER_TOKEN" 200 "job:$LAST_AUDITED_JOB_ID:Running"

   testApi "stop_audited_job" "{\"audited_job_id\": \"$LAST_AUDITED_JOB_ID\"}" $USER_TOKEN 200

   sleep 1 

   testApi "get_session" '{"include_jobs": true}'  "$USER_TOKEN" 200 "None"
}

# This test requires that you have an RStudio project called TestProjectRStudio1 and set TEST_PROJECT_ID
startSessionProject()
{
   echo -e "\n=== Start startSessionProject\n\n"
   if [ "$TEST_PROJECT_ID" != "" ] ; then
      testApi "launch_session" "{\"workbench\":\"RStudio\", \"project_id\": \"$TEST_PROJECT_ID\", \"working_directory\":\"$TEST_PROJECT_DIR\", \"launch_parameters\":{\"name\":\"API:User RStudio\",\"cluster\":\"${CLUSTER}\",\"placement_constraints\":[],\"resource_limits\":[],\"queues\":[],\"container_image\":\"\",\"default_image\":\"\",\"container_images\":[\"\"]}}" "$USER_TOKEN" 

      SESSION_ID1=$LAST_SESSION_ID

      testApi "get_session" "{\"session_id\": \"$SESSION_ID1\"}"  "$USER_TOKEN" 200 "running: $SESSION_ID1"

      sleep 5
      testApi "stop_session" "{\"session_ids\": \"$SESSION_ID1\", \"user\": \"$SESSION_USER1\"}" "$ADMIN_TOKEN"

      testApi "launch_session" "{\"workbench\":\"RStudio\", \"working_directory\":\"~/TestProjectRStudio1\", \"launch_parameters\":{\"name\":\"API:User RStudio\",\"cluster\":\"${CLUSTER}\",\"placement_constraints\":[],\"resource_limits\":[],\"queues\":[],\"container_image\":\"\",\"default_image\":\"\",\"container_images\":[\"\"]}}" "$USER_TOKEN" 

      SESSION_ID1=$LAST_SESSION_ID

      testApi "get_session" "{\"session_id\": \"$SESSION_ID1\"}"  "$USER_TOKEN" 200 "running: $SESSION_ID1"

      sleep 5
      testApi "stop_session" "{\"session_ids\": \"$SESSION_ID1\", \"user\": \"$SESSION_USER1\"}" "$ADMIN_TOKEN"

      testApi "launch_session" "{\"workbench\":\"VS Code\", \"project_id\": \"$TEST_PROJECT_ID\", \"working_directory\":\"$TEST_PROJECT_DIR\", \"launch_parameters\":{\"name\":\"API:User VS Code\",\"cluster\":\"${CLUSTER}\",\"placement_constraints\":[],\"resource_limits\":[],\"queues\":[],\"container_image\":\"\",\"default_image\":\"\",\"container_images\":[\"\"]}}" "$USER_TOKEN" 

      SESSION_ID1=$LAST_SESSION_ID

      testApi "get_session" "{\"session_id\": \"$SESSION_ID1\"}"  "$USER_TOKEN" 200 "running: $SESSION_ID1"

      sleep 5
      testApi "stop_session" "{\"session_ids\": \"$SESSION_ID1\", \"user\": \"$SESSION_USER1\"}" "$ADMIN_TOKEN"

      testApi "launch_session" "{\"workbench\":\"VS Code\", \"working_directory\":\"~/TestProjectRStudio1\", \"launch_parameters\":{\"name\":\"API:User VS Code\",\"cluster\":\"${CLUSTER}\",\"placement_constraints\":[],\"resource_limits\":[],\"queues\":[],\"container_image\":\"\",\"default_image\":\"\",\"container_images\":[\"\"]}}" "$USER_TOKEN" 

      SESSION_ID1=$LAST_SESSION_ID

      testApi "get_session" "{\"session_id\": \"$SESSION_ID1\"}"  "$USER_TOKEN" 200 "running: $SESSION_ID1"

      sleep 5
      testApi "stop_session" "{\"session_ids\": \"$SESSION_ID1\", \"user\": \"$SESSION_USER1\"}" "$ADMIN_TOKEN"

   fi

   echo -e "\n=== End startSessionProject\n\n"
}

pwbJobsStartStop()
{
   CURRENT_TEST=pwbJobsStartStop

   testApi "launch_job" "{\"job\":{\"cluster\":\"${CLUSTER}\", \"name\":\"JobTest.R\", \"exe\":\"/bin/bash\", \"environment\":[{\"name\":\"RSTUDIO_WORKBENCH_JOB\", \"value\":\"1\"}], \"tags\":[\"rstudio-r-script-job:/tmp/JobTest.R\", \"job-runtime-env:R\"], \"args\":[\"-c\",\"R --slave --no-save --no-restore -f /tmp/JobTest.R\"]}}" $USER_TOKEN 200

   testApi "get_session" '{"include_jobs": true}'  "$USER_TOKEN" 200 "Just launched workbench job"

   echo "Launched job: $LAST_JOB_ID"
   testApi "get_session" '{"include_jobs": true}'  "$USER_TOKEN" 200 "job:$LAST_JOB_ID:Running"

   sleep 1

   echo "Stopping job: $LAST_JOB_ID"

   testApi "stop_job" "{\"job_id\": \"$LAST_JOB_ID\"}" $USER_TOKEN 200

   sleep 1 

   testApi "get_session" '{"include_jobs": true}'  "$USER_TOKEN" 200 "None"
}

# ===
# Run tests
# ===

stopAllSessions

basicRSessionTest

basicVSCodeSessionTest

basicPositronSessionTest

projectVSCodeSessionTest

basicJupyterSessionTest

suspendSessionTest

forceQuitTest

pwbAuditedJobsStartOutput

pwbAuditedJobsStartStop

pwbJobsStartOutput

pwbJobsStartStop

startSessionProject

# lists sessions and jobs - useful for testing
simpleGetTest

startStopResume

startStopResumeProject

startStopResumeProjectId

if [ "$numErrors" == "0" ] ; then
  echo "All $numSuccess tests passed!"
else
  echo "Found: $numErrors failed and $numSuccess passed"
fi

exit $numErrors
