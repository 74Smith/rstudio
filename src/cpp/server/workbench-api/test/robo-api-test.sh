#!/bin/bash

#
# robo-api-test.sh - Workbench API Test Suite
#
# A robust API test framework for Posit Workbench that supports:
#   - Real-time session state waiting (no sleeps needed)
#   - Modular test structure with individual test selection
#   - Comprehensive logging with verbosity controls
#   - Clean session lifecycle management
#
# Prerequisites:
#   1. Run add-api-tokens.sh first to set up the api tokens
#   2. Configure test-tokens-local.sh for your environment
#
# Usage:
#   ./robo-api-test.sh                    # Run all tests
#   ./robo-api-test.sh --list             # List available tests
#   ./robo-api-test.sh --test <name>      # Run a specific test
#   ./robo-api-test.sh --test <n1> <n2>   # Run multiple tests
#   ./robo-api-test.sh --verbose          # Enable verbose output
#   ./robo-api-test.sh --json-verbose     # Show full JSON responses
#   ./robo-api-test.sh --help             # Show help
#

set -o pipefail

# ============================================================================
# Configuration Defaults (can be overridden in test-tokens-local.sh)
# ============================================================================

CURL_EXTRA_ARGS=""
JSON_VERBOSE=false
TEST_VERBOSE=true
CLUSTER=Local
WAIT_TIMEOUT=60           # Max seconds to wait for session state changes
WAIT_POLL_INTERVAL=0.5    # Seconds between state checks when not using timestamps

# ============================================================================
# Color Output
# ============================================================================

RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
BLUE='\033[0;34m'
CYAN='\033[0;36m'
NC='\033[0m' # No Color

# Terminal states that indicate a session cannot reach the desired state
TERMINAL_STATES="failed"

# ============================================================================
# Global State
# ============================================================================

# Script start time for elapsed timestamps
SCRIPT_START_TIME=$(date +%s)

LAST_SESSION_ID=""
LAST_JOB_ID=""
LAST_AUDITED_JOB_ID=""
LAST_MOST_RECENT_TIME=""
ALL_SESSION_IDS=""
ALL_SESSION_STATES=""
ACTIVE_JOB_IDS=""
ACTIVE_JOB_STATES=""
LAST_API_RESPONSE=""
LAST_HTTP_STATUS=""

CURRENT_TEST="unset"
NUM_ERRORS=0
NUM_SUCCESS=0
NUM_SKIPPED=0

# Temp files
TEST_RESP_OUT=""
TEST_CURL_OUT=""

# ============================================================================
# Source Configuration
# ============================================================================

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$SCRIPT_DIR" || exit 1

# Copy test file if needed
if [ ! -f "/tmp/JobTest.R" ] ; then
  cp JobTest.R /tmp 2>/dev/null || true
fi

source test-tokens.sh

# ============================================================================
# Logging Functions
# ============================================================================

# Get elapsed time as mm:ss.mmm (minutes:seconds.milliseconds)
get_timestamp() {
    local now_ms=$(($(date +%s%N) / 1000000))
    local start_ms=$((SCRIPT_START_TIME * 1000))
    local elapsed_ms=$((now_ms - start_ms))
    local mins=$((elapsed_ms / 60000))
    local secs=$(( (elapsed_ms % 60000) / 1000 ))
    local ms=$((elapsed_ms % 1000))
    printf "%02d:%02d.%03d" $mins $secs $ms
}

log_info() {
    echo -e "[$(get_timestamp)] ${BLUE}[INFO]${NC} $*"
}

log_success() {
    echo -e "[$(get_timestamp)] ${GREEN}[PASS]${NC} $*"
}

log_error() {
    echo -e "[$(get_timestamp)] ${RED}[FAIL]${NC} $*"
}

log_warn() {
    echo -e "[$(get_timestamp)] ${YELLOW}[WARN]${NC} $*"
}

log_debug() {
    if [ "$TEST_VERBOSE" = "true" ]; then
        echo -e "[$(get_timestamp)] ${CYAN}[DEBUG]${NC} $*"
    fi
}

log_test_start() {
    echo ""
    echo -e "[$(get_timestamp)] ${CYAN}═══════════════════════════════════════════════════════════════${NC}"
    echo -e "[$(get_timestamp)] ${CYAN}  TEST: $1${NC}"
    echo -e "[$(get_timestamp)] ${CYAN}═══════════════════════════════════════════════════════════════${NC}"
}

log_test_end() {
    echo -e "[$(get_timestamp)] ${CYAN}─── End: $1${NC}"
    echo ""
}

# ============================================================================
# Test Result Tracking
# ============================================================================

report_error() {
    log_error "[$CURRENT_TEST] $1"
    NUM_ERRORS=$((NUM_ERRORS + 1))
}

report_success() {
    if [ "$TEST_VERBOSE" = "true" ]; then
        log_success "[$CURRENT_TEST] $*"
    fi
    NUM_SUCCESS=$((NUM_SUCCESS + 1))
}

report_skip() {
    log_warn "[$CURRENT_TEST] SKIPPED: $1"
    NUM_SKIPPED=$((NUM_SKIPPED + 1))
}

# ============================================================================
# API Call Function
# ============================================================================

# Call the Workbench API
# Usage: call_api <method> <params_json> <token> [expected_status]
# Returns: 0 on success (expected status matched), 1 on failure
# Sets: LAST_API_RESPONSE, LAST_HTTP_STATUS, and various session/job globals
call_api() {
    local method="$1"
    local params="$2"
    local token="$3"
    local expected_status="${4:-200}"
    
    local params_json=""
    if [ -n "$params" ] && [ "$params" != "{}" ]; then
        params_json=", \"kwparams\":$params"
    fi

    log_debug "API: $method ${params:+with params: $params}"

    TEST_RESP_OUT=$(mktemp)
    TEST_CURL_OUT=$(mktemp)

    curl $CURL_EXTRA_ARGS \
        --write-out "HTTP_STATUS:%{http_code}\nTIME:%{time_total}\n" \
        --output "$TEST_RESP_OUT" \
        --silent \
        -H "Content-Type: application/json" \
        -H "Authorization: Bearer $token" \
        -d "{\"method\":\"$method\" $params_json}" \
        "$SERVER_URL/api/$method" > "$TEST_CURL_OUT" 2>&1

    local curl_exit=$?

    if [ $curl_exit -ne 0 ]; then
        report_error "curl failed with exit code $curl_exit"
        rm -f "$TEST_RESP_OUT" "$TEST_CURL_OUT"
        return 1
    fi

    LAST_HTTP_STATUS=$(grep "HTTP_STATUS:" "$TEST_CURL_OUT" | sed 's/HTTP_STATUS://')
    local response_time=$(grep "TIME:" "$TEST_CURL_OUT" | sed 's/TIME://')
    LAST_API_RESPONSE=$(cat "$TEST_RESP_OUT")

    log_debug "HTTP $LAST_HTTP_STATUS (${response_time}s)"

    # Check HTTP status
    if [ "$LAST_HTTP_STATUS" != "$expected_status" ]; then
        report_error "Expected HTTP $expected_status, got $LAST_HTTP_STATUS"
        if [ "$JSON_VERBOSE" = "true" ]; then
            echo "Response: $LAST_API_RESPONSE"
        fi
        rm -f "$TEST_RESP_OUT" "$TEST_CURL_OUT"
        return 1
    fi

    # Handle non-JSON responses
    if [ "$method" = "get_job_output" ] || [ "$method" = "get_audited_job_output" ]; then
        if [ "$JSON_VERBOSE" = "true" ]; then
            cat "$TEST_RESP_OUT"
        fi
        rm -f "$TEST_RESP_OUT" "$TEST_CURL_OUT"
        return 0
    fi

    # Validate JSON
    if ! jq '.' < "$TEST_RESP_OUT" > /dev/null 2>&1; then
        report_error "Invalid JSON response: $LAST_API_RESPONSE"
        rm -f "$TEST_RESP_OUT" "$TEST_CURL_OUT"
        return 1
    fi

    if [ "$JSON_VERBOSE" = "true" ]; then
        jq '.' < "$TEST_RESP_OUT"
    fi

    # Check for JSON-RPC errors (except for expected 400 errors)
    local api_error
    api_error=$(jq -r '.error // empty' < "$TEST_RESP_OUT")
    if [ -n "$api_error" ] && [ "$expected_status" != "400" ]; then
        report_error "API error: $api_error"
        rm -f "$TEST_RESP_OUT" "$TEST_CURL_OUT"
        return 1
    fi

    # Extract useful data from responses
    case "$method" in
        launch_session)
            LAST_SESSION_ID=$(jq -r '.result.id // empty' < "$TEST_RESP_OUT")
            [ -n "$LAST_SESSION_ID" ] && log_debug "Launched session: $LAST_SESSION_ID"
            ;;
        launch_job)
            LAST_JOB_ID=$(jq -r '.result.job.id // empty' < "$TEST_RESP_OUT")
            [ -n "$LAST_JOB_ID" ] && log_debug "Launched job: $LAST_JOB_ID"
            ;;
        launch_audited_job)
            LAST_AUDITED_JOB_ID=$(jq -r '.result.audited_job.id // empty' < "$TEST_RESP_OUT")
            [ -n "$LAST_AUDITED_JOB_ID" ] && log_debug "Launched audited job: $LAST_AUDITED_JOB_ID"
            ;;
        get_session)
            ALL_SESSION_IDS=$(jq -r '.result.sessions[]?.id // empty' < "$TEST_RESP_OUT" | tr '\n' ',' | sed 's/,$//')
            ALL_SESSION_STATES=$(jq -r '.result.sessions[]?.activity_state // empty' < "$TEST_RESP_OUT" | tr '\n' ',' | sed 's/,$//')
            LAST_MOST_RECENT_TIME=$(jq -r '.result.timestamp // empty' < "$TEST_RESP_OUT")
            
            # Extract active jobs (exclude Finished)
            if jq -e '.result.jobs' < "$TEST_RESP_OUT" > /dev/null 2>&1; then
                ACTIVE_JOB_IDS=$(jq -r '.result.jobs[] | select(.status != "Finished") | .id' < "$TEST_RESP_OUT" | tr '\n' ',' | sed 's/,$//')
                ACTIVE_JOB_STATES=$(jq -r '.result.jobs[] | select(.status != "Finished") | .status' < "$TEST_RESP_OUT" | tr '\n' ',' | sed 's/,$//')
            else
                ACTIVE_JOB_IDS=""
                ACTIVE_JOB_STATES=""
            fi
            ;;
    esac

    rm -f "$TEST_RESP_OUT" "$TEST_CURL_OUT"
    return 0
}

# ============================================================================
# Session State Waiting Functions
# ============================================================================

# Check if a state is a terminal/failed state that won't transition further
is_terminal_state() {
    local state="$1"
    echo "$TERMINAL_STATES" | grep -qw "$state"
}

# Wait for sessions to reach a specific activity_state
# Usage: wait_for_sessions_running <expected_count> [timeout_seconds]
# Returns: 0 if condition met, 1 on timeout, 2 on terminal state detected
wait_for_sessions_running() {
    local expected_count="${1:-1}"
    local timeout="${2:-$WAIT_TIMEOUT}"
    local start_time=$(date +%s)
    local timestamp="$LAST_MOST_RECENT_TIME"

    log_info "Waiting for $expected_count session(s) to reach 'running' state (timeout: ${timeout}s)..."

    while true; do
        local elapsed=$(($(date +%s) - start_time))
        if [ $elapsed -ge $timeout ]; then
            report_error "Timeout waiting for sessions to be running after ${timeout}s"
            return 1
        fi

        local params="{\"include_projects\": true, \"include_jobs\": true"
        if [ -n "$timestamp" ]; then
            params="$params, \"timestamp\": $timestamp"
        fi
        params="$params}"

        if ! call_api "get_session" "$params" "$USER_TOKEN" 200; then
            log_warn "get_session call failed, retrying..."
            sleep "$WAIT_POLL_INTERVAL"
            continue
        fi

        # Count running sessions
        local running_count
        running_count=$(echo "$LAST_API_RESPONSE" | jq '[.result.sessions[] | select(.activity_state == "running")] | length')

        # Check for any sessions in terminal/failed states
        local failed_sessions
        failed_sessions=$(echo "$LAST_API_RESPONSE" | jq -r '[.result.sessions[] | select(.activity_state == "failed")] | length')
        
        if [ "$failed_sessions" -gt 0 ]; then
            local failed_ids
            failed_ids=$(echo "$LAST_API_RESPONSE" | jq -r '[.result.sessions[] | select(.activity_state == "failed") | .id] | join(",")')
            report_error "Session(s) [$failed_ids] entered 'failed' state - aborting wait"
            return 2
        fi

        log_debug "Running sessions: $running_count / $expected_count (elapsed: ${elapsed}s)"

        if [ "$running_count" -ge "$expected_count" ]; then
            log_success "All $expected_count session(s) are now running"
            return 0
        fi

        # Update timestamp for next wait call
        timestamp="$LAST_MOST_RECENT_TIME"
    done
}

# Wait for sessions to be removed from the model (after clean stop)
# Usage: wait_for_sessions_removed [session_ids] [timeout_seconds]
# If session_ids is empty, waits for ALL sessions to be removed
# Returns: 0 if condition met, 1 on timeout
wait_for_sessions_removed() {
    local target_ids="$1"
    local timeout="${2:-$WAIT_TIMEOUT}"
    local start_time=$(date +%s)
    local timestamp="$LAST_MOST_RECENT_TIME"

    if [ -n "$target_ids" ]; then
        log_info "Waiting for session(s) [$target_ids] to be removed (timeout: ${timeout}s)..."
    else
        log_info "Waiting for all sessions to be removed (timeout: ${timeout}s)..."
    fi

    while true; do
        local elapsed=$(($(date +%s) - start_time))
        if [ $elapsed -ge $timeout ]; then
            report_error "Timeout waiting for sessions to be removed after ${timeout}s"
            return 1
        fi

        local params="{\"include_projects\": true, \"include_jobs\": true"
        if [ -n "$timestamp" ]; then
            params="$params, \"timestamp\": $timestamp"
        fi
        params="$params}"

        if ! call_api "get_session" "$params" "$USER_TOKEN" 200; then
            log_warn "get_session call failed, retrying..."
            sleep "$WAIT_POLL_INTERVAL"
            continue
        fi

        local remaining_ids
        remaining_ids=$(echo "$LAST_API_RESPONSE" | jq -r '.result.sessions[]?.id // empty' | tr '\n' ',' | sed 's/,$//')

        if [ -z "$target_ids" ]; then
            # Wait for all sessions to be removed
            if [ -z "$remaining_ids" ]; then
                log_success "All sessions have been removed"
                return 0
            fi
            log_debug "Remaining sessions: $remaining_ids (elapsed: ${elapsed}s)"
        else
            # Wait for specific sessions to be removed
            local all_removed=true
            for id in $(echo "$target_ids" | tr ',' ' '); do
                if echo ",$remaining_ids," | grep -q ",$id,"; then
                    all_removed=false
                    break
                fi
            done
            
            if [ "$all_removed" = "true" ]; then
                log_success "Target session(s) have been removed"
                return 0
            fi
            log_debug "Target sessions still present (elapsed: ${elapsed}s)"
        fi

        # Update timestamp for next wait call
        timestamp="$LAST_MOST_RECENT_TIME"
    done
}

# Wait for sessions to reach a specific state (generic)
# Usage: wait_for_session_state <session_id> <target_state> [timeout_seconds]
# Returns: 0 if condition met, 1 on timeout, 2 on terminal state detected
wait_for_session_state() {
    local session_id="$1"
    local target_state="$2"
    local timeout="${3:-$WAIT_TIMEOUT}"
    local start_time=$(date +%s)
    local timestamp="$LAST_MOST_RECENT_TIME"

    log_info "Waiting for session $session_id to reach '$target_state' (timeout: ${timeout}s)..."

    while true; do
        local elapsed=$(($(date +%s) - start_time))
        if [ $elapsed -ge $timeout ]; then
            report_error "Timeout waiting for session state '$target_state' after ${timeout}s"
            return 1
        fi

        local params="{\"session_id\": \"$session_id\""
        if [ -n "$timestamp" ]; then
            params="$params, \"timestamp\": $timestamp"
        fi
        params="$params}"

        if ! call_api "get_session" "$params" "$USER_TOKEN" 200; then
            log_warn "get_session call failed, retrying..."
            sleep "$WAIT_POLL_INTERVAL"
            continue
        fi

        local current_state
        current_state=$(echo "$LAST_API_RESPONSE" | jq -r '.result.sessions[0]?.activity_state // empty')

        log_debug "Session $session_id state: $current_state (target: $target_state, elapsed: ${elapsed}s)"

        if [ "$current_state" = "$target_state" ]; then
            log_success "Session $session_id reached state: $target_state"
            return 0
        fi

        # Check if we hit a terminal state that isn't our target
        if [ "$current_state" = "failed" ] && [ "$target_state" != "failed" ]; then
            report_error "Session $session_id entered 'failed' state instead of '$target_state' - aborting wait"
            return 2
        fi

        # Update timestamp for next wait call
        timestamp="$LAST_MOST_RECENT_TIME"
    done
}

# Wait for all active jobs to complete
# Usage: wait_for_jobs_complete [timeout_seconds]
# Returns: 0 if condition met, 1 on timeout
wait_for_jobs_complete() {
    local timeout="${1:-$WAIT_TIMEOUT}"
    local start_time=$(date +%s)
    local timestamp="$LAST_MOST_RECENT_TIME"

    log_info "Waiting for all jobs to complete (timeout: ${timeout}s)..."

    while true; do
        local elapsed=$(($(date +%s) - start_time))
        if [ $elapsed -ge $timeout ]; then
            report_error "Timeout waiting for jobs to complete after ${timeout}s"
            return 1
        fi

        local params="{\"include_jobs\": true"
        if [ -n "$timestamp" ]; then
            params="$params, \"timestamp\": $timestamp"
        fi
        params="$params}"

        if ! call_api "get_session" "$params" "$USER_TOKEN" 200; then
            log_warn "get_session call failed, retrying..."
            sleep "$WAIT_POLL_INTERVAL"
            continue
        fi

        if [ -z "$ACTIVE_JOB_IDS" ]; then
            log_success "All jobs have completed"
            return 0
        fi

        log_debug "Active jobs: $ACTIVE_JOB_IDS (elapsed: ${elapsed}s)"
        
        # Update timestamp for next wait call
        timestamp="$LAST_MOST_RECENT_TIME"
    done
}

# ============================================================================
# Helper Functions
# ============================================================================

# Build launch parameters JSON
build_launch_params() {
    local name="$1"
    local cluster="${2:-$CLUSTER}"
    
    echo "{\"name\":\"$name\",\"cluster\":\"$cluster\",\"placement_constraints\":[],\"resource_limits\":[],\"queues\":[],\"container_image\":\"\",\"default_image\":\"\",\"container_images\":[\"\"]}"
}

# Stop all sessions for the current user
stop_all_sessions() {
    log_info "Cleaning up: stopping all sessions..."
    
    if ! call_api "get_session" '{"include_projects": true, "include_jobs": true}' "$USER_TOKEN" 200; then
        log_warn "Failed to get sessions for cleanup"
        return 1
    fi

    if [ -n "$ALL_SESSION_IDS" ]; then
        log_info "Stopping sessions: $ALL_SESSION_IDS"
        if call_api "stop_session" "{\"session_ids\": \"$ALL_SESSION_IDS\"}" "$USER_TOKEN" 200; then
            wait_for_sessions_removed "" 30
        fi
    else
        log_debug "No sessions to clean up"
    fi
}

# Assert that a condition is true
assert_equals() {
    local expected="$1"
    local actual="$2"
    local message="$3"

    if [ "$expected" = "$actual" ]; then
        report_success "$message: expected='$expected'"
    else
        report_error "$message: expected='$expected', got='$actual'"
        return 1
    fi
}

assert_not_empty() {
    local value="$1"
    local message="$2"

    if [ -n "$value" ]; then
        report_success "$message"
    else
        report_error "$message: value is empty"
        return 1
    fi
}

assert_empty() {
    local value="$1"
    local message="$2"

    if [ -z "$value" ]; then
        report_success "$message"
    else
        report_error "$message: expected empty, got '$value'"
        return 1
    fi
}

# ============================================================================
# Test Definitions
# ============================================================================

# Test registry - add tests here
declare -A TESTS
declare -a TEST_ORDER

register_test() {
    local name="$1"
    local description="$2"
    TESTS["$name"]="$description"
    TEST_ORDER+=("$name")
}

# Register all available tests
register_test "auth_basic" "Basic authentication and authorization tests"
register_test "session_rstudio" "RStudio session lifecycle test"
register_test "session_vscode" "VS Code session lifecycle test"
register_test "session_positron" "Positron session lifecycle test"
register_test "session_jupyter" "JupyterLab session lifecycle test"
register_test "session_suspend_resume" "Session suspend and resume test"
register_test "session_force_quit" "Session force quit test"
register_test "session_project" "Session with project test"
register_test "jobs_basic" "Basic workbench jobs test"
register_test "jobs_audited" "Audited jobs test"
register_test "get_session_fields" "Get session with field filtering"

# ============================================================================
# Test Implementations
# ============================================================================

test_auth_basic() {
    CURRENT_TEST="auth_basic"
    log_test_start "Basic Authentication Tests"

    # Valid user token
    call_api "get_compute_envs" '{}' "$USER_TOKEN" 200
    report_success "User token: get_compute_envs"

    # Invalid token
    call_api "get_compute_envs" '{}' "$BAD_TOKEN" 401
    report_success "Bad token rejected"

    # No user token
    call_api "get_compute_envs" '{}' "$NOUSER_TOKEN" 401
    report_success "No-user token rejected"

    # User can get their own compute envs
    call_api "get_compute_envs" "{\"user\":\"${SESSION_USER1}\"}" "$USER_TOKEN" 200
    report_success "User can query own compute_envs"

    # User cannot get other user's compute envs
    call_api "get_compute_envs" "{\"user\":\"${SESSION_USER2}\"}" "$USER_TOKEN" 401
    report_success "User cannot query other user's compute_envs"

    # Admin can get other user's compute envs
    call_api "get_compute_envs" "{\"user\":\"${SESSION_USER2}\"}" "$ADMIN_TOKEN" 200
    report_success "Admin can query other user's compute_envs"

    # Super admin can get any user's compute envs
    call_api "get_compute_envs" "{\"user\":\"${SESSION_USER1}\"}" "$SUPER_ADMIN_TOKEN" 200
    call_api "get_compute_envs" "{\"user\":\"${SESSION_USER2}\"}" "$SUPER_ADMIN_TOKEN" 200
    report_success "Super admin can query any user's compute_envs"

    log_test_end "auth_basic"
}

test_session_rstudio() {
    CURRENT_TEST="session_rstudio"
    log_test_start "RStudio Session Lifecycle"

    # Ensure clean state
    call_api "get_session" '{"include_projects": true, "include_jobs": true}' "$USER_TOKEN" 200
    assert_empty "$ALL_SESSION_IDS" "Start with no sessions"

    # Test: Invalid token cannot launch
    local launch_params
    launch_params=$(build_launch_params "API:Invalid RStudio")
    call_api "launch_session" "{\"workbench\":\"RStudio\", \"launch_parameters\":$launch_params, \"username\":\"${SESSION_USER1}\"}" "$BAD_TOKEN" 401
    report_success "Bad token cannot launch session"

    # Test: Admin (non-super) cannot launch for user
    call_api "launch_session" "{\"workbench\":\"RStudio\", \"launch_parameters\":$launch_params, \"username\":\"${SESSION_USER1}\"}" "$ADMIN_TOKEN" 401
    report_success "Admin token cannot launch session for user"

    # Test: User cannot launch for different user
    call_api "launch_session" "{\"workbench\":\"RStudio\", \"launch_parameters\":$launch_params, \"username\":\"${SESSION_USER2}\"}" "$USER_TOKEN" 401
    report_success "User cannot launch session for other user"

    # Launch 3 sessions with different tokens
    launch_params=$(build_launch_params "API:SA-User1-RStudio-1")
    call_api "launch_session" "{\"workbench\":\"RStudio\", \"launch_parameters\":$launch_params, \"username\":\"${SESSION_USER1}\"}" "$SUPER_ADMIN_TOKEN" 200
    local session1="$LAST_SESSION_ID"
    assert_not_empty "$session1" "Super admin launched session 1"

    launch_params=$(build_launch_params "API:SA-User1-RStudio-2")
    call_api "launch_session" "{\"workbench\":\"RStudio\", \"launch_parameters\":$launch_params, \"username\":\"${SESSION_USER1}\"}" "$SUPER_ADMIN_TOKEN" 200
    local session2="$LAST_SESSION_ID"
    assert_not_empty "$session2" "Super admin launched session 2"

    launch_params=$(build_launch_params "API:User-RStudio-3")
    call_api "launch_session" "{\"workbench\":\"RStudio\", \"launch_parameters\":$launch_params, \"username\":\"${SESSION_USER1}\"}" "$USER_TOKEN" 200
    local session3="$LAST_SESSION_ID"
    assert_not_empty "$session3" "User launched session 3"

    # Wait for all 3 sessions to be running (uses real-time wait!)
    wait_for_sessions_running 3

    # Verify we can query individual sessions
    call_api "get_session" "{\"session_id\": \"$session1\"}" "$USER_TOKEN" 200
    report_success "Can query session 1"

    call_api "get_session" "{\"session_id\": \"$session2\"}" "$USER_TOKEN" 200
    report_success "Can query session 2"

    # Test admin query for user sessions
    call_api "get_session" "{\"user\": \"$SESSION_USER1\"}" "$ADMIN_TOKEN" 200
    report_success "Admin can query user sessions"

    # Test mismatched user query
    call_api "get_session" "{\"user\": \"$SESSION_USER2\"}" "$USER_TOKEN" 401
    report_success "User cannot query other user's sessions"

    # Stop all 3 sessions using different tokens
    call_api "stop_session" "{\"session_ids\": \"$session3\"}" "$USER_TOKEN" 200
    report_success "User stopped session 3"

    call_api "stop_session" "{\"session_ids\": \"$session1\", \"user\": \"$SESSION_USER1\"}" "$ADMIN_TOKEN" 200
    report_success "Admin stopped session 1"

    call_api "stop_session" "{\"session_ids\": \"$session2\", \"user\": \"$SESSION_USER1\"}" "$SUPER_ADMIN_TOKEN" 200
    report_success "Super admin stopped session 2"

    # Wait for sessions to be fully removed (uses real-time wait!)
    wait_for_sessions_removed "$session1,$session2,$session3"

    # Verify clean state
    call_api "get_session" '{}' "$USER_TOKEN" 200
    assert_empty "$ALL_SESSION_IDS" "All sessions removed"

    log_test_end "session_rstudio"
}

test_session_vscode() {
    CURRENT_TEST="session_vscode"
    log_test_start "VS Code Session Lifecycle"

    local launch_params
    
    # Launch 2 sessions
    launch_params=$(build_launch_params "API:VSCode-1")
    call_api "launch_session" "{\"workbench\": \"VS Code\", \"launch_parameters\":$launch_params, \"username\":\"${SESSION_USER1}\"}" "$SUPER_ADMIN_TOKEN" 200
    local session1="$LAST_SESSION_ID"
    assert_not_empty "$session1" "Launched VS Code session 1"

    launch_params=$(build_launch_params "API:VSCode-2")
    call_api "launch_session" "{\"workbench\": \"VS Code\", \"launch_parameters\":$launch_params, \"username\":\"${SESSION_USER1}\"}" "$USER_TOKEN" 200
    local session2="$LAST_SESSION_ID"
    assert_not_empty "$session2" "Launched VS Code session 2"

    # Wait for sessions to be running
    wait_for_sessions_running 2

    # Stop sessions
    call_api "stop_session" "{\"session_ids\": \"$session1,$session2\"}" "$USER_TOKEN" 200
    report_success "Stopped VS Code sessions"

    # Wait for sessions to be removed
    wait_for_sessions_removed "$session1,$session2"

    log_test_end "session_vscode"
}

test_session_positron() {
    CURRENT_TEST="session_positron"
    log_test_start "Positron Session Lifecycle"

    local launch_params
    
    launch_params=$(build_launch_params "API:Positron-1")
    call_api "launch_session" "{\"workbench\": \"Positron\", \"launch_parameters\":$launch_params, \"username\":\"${SESSION_USER1}\"}" "$USER_TOKEN" 200
    local session1="$LAST_SESSION_ID"
    assert_not_empty "$session1" "Launched Positron session"

    if ! wait_for_sessions_running 1; then
        log_warn "Positron session did not reach running state (may be expected if Positron is not configured)"
    fi

    call_api "stop_session" "{\"session_ids\": \"$session1\"}" "$USER_TOKEN" 200
    wait_for_sessions_removed "$session1"

    log_test_end "session_positron"
}

test_session_jupyter() {
    CURRENT_TEST="session_jupyter"
    log_test_start "JupyterLab Session Lifecycle"

    local launch_params
    
    # Launch 2 Jupyter sessions
    launch_params=$(build_launch_params "API:Jupyter-1")
    call_api "launch_session" "{\"workbench\": \"JupyterLab\", \"launch_parameters\":$launch_params, \"username\":\"${SESSION_USER1}\"}" "$SUPER_ADMIN_TOKEN" 200
    local session1="$LAST_SESSION_ID"
    assert_not_empty "$session1" "Launched Jupyter session 1"

    launch_params=$(build_launch_params "API:Jupyter-2")
    call_api "launch_session" "{\"workbench\": \"JupyterLab\", \"launch_parameters\":$launch_params, \"username\":\"${SESSION_USER1}\"}" "$USER_TOKEN" 200
    local session2="$LAST_SESSION_ID"
    assert_not_empty "$session2" "Launched Jupyter session 2"

    # Wait for sessions - if they fail, that's still a valid result to test
    if ! wait_for_sessions_running 2; then
        log_warn "Jupyter sessions did not reach running state (may be expected if Jupyter is not configured)"
    fi

    # Stop sessions
    call_api "stop_session" "{\"session_ids\": \"$session1,$session2\"}" "$USER_TOKEN" 200
    wait_for_sessions_removed "$session1,$session2"

    log_test_end "session_jupyter"
}

test_session_suspend_resume() {
    CURRENT_TEST="session_suspend_resume"
    log_test_start "Session Suspend and Resume"

    local launch_params
    launch_params=$(build_launch_params "API:SuspendResume")

    # Launch RStudio session
    call_api "launch_session" "{\"workbench\":\"RStudio\", \"name\": \"Suspend Test Session\", \"username\":\"${SESSION_USER1}\", \"launch_parameters\":$launch_params}" "$USER_TOKEN" 200
    local session_id="$LAST_SESSION_ID"
    assert_not_empty "$session_id" "Launched session for suspend test"

    if ! wait_for_sessions_running 1; then
        log_warn "Session failed to start, skipping suspend test"
        call_api "stop_session" "{\"session_ids\": \"$session_id\"}" "$USER_TOKEN" 200
        wait_for_sessions_removed "$session_id" 30
        log_test_end "session_suspend_resume"
        return
    fi

    # RStudio sessions need a few seconds after "running" before they're suspendable
    # (the R process needs to initialize and reach an idle state)
    log_info "Waiting 5 seconds for session to become suspendable..."
    sleep 5

    # Suspend the session
    log_info "Suspending session..."
    call_api "stop_session" "{\"session_ids\": \"$session_id\", \"suspend\": true}" "$USER_TOKEN" 200
    report_success "Suspend request sent"

    # Wait for suspended state
    if ! wait_for_session_state "$session_id" "suspended"; then
        log_warn "Session failed to suspend, cleaning up..."
        call_api "stop_session" "{\"session_ids\": \"$session_id\"}" "$USER_TOKEN" 200
        wait_for_sessions_removed "$session_id" 30
        log_test_end "session_suspend_resume"
        return
    fi

    # Resume the session
    log_info "Resuming session..."
    local resume_params="{\"name\":\"Resumed Session\",\"cluster\":\"${CLUSTER}\",\"placement_constraints\":[],\"resource_limits\":[],\"queues\":[]}"
    if ! call_api "resume_session" "{\"session_id\": \"$session_id\", \"username\":\"${SESSION_USER1}\", \"launch_parameters\":$resume_params}" "$USER_TOKEN" 200; then
        log_warn "Resume request failed, cleaning up..."
        call_api "stop_session" "{\"session_ids\": \"$session_id\"}" "$USER_TOKEN" 200
        wait_for_sessions_removed "$session_id" 30
        log_test_end "session_suspend_resume"
        return
    fi
    report_success "Resume request sent"

    # Wait for running state
    if ! wait_for_session_state "$session_id" "running"; then
        log_warn "Session failed to resume, cleaning up..."
    fi

    # Clean up
    call_api "stop_session" "{\"session_ids\": \"$session_id\"}" "$USER_TOKEN" 200
    wait_for_sessions_removed "$session_id"

    log_test_end "session_suspend_resume"
}

test_session_force_quit() {
    CURRENT_TEST="session_force_quit"
    log_test_start "Session Force Quit"

    local launch_params
    launch_params=$(build_launch_params "API:ForceQuit")

    call_api "launch_session" "{\"workbench\":\"RStudio\", \"launch_parameters\":$launch_params, \"username\":\"${SESSION_USER1}\"}" "$USER_TOKEN" 200
    local session_id="$LAST_SESSION_ID"
    assert_not_empty "$session_id" "Launched session for force quit test"

    if ! wait_for_sessions_running 1; then
        log_warn "Session failed to start, cleaning up..."
        call_api "stop_session" "{\"session_ids\": \"$session_id\"}" "$USER_TOKEN" 200
        wait_for_sessions_removed "$session_id" 30
        log_test_end "session_force_quit"
        return
    fi

    # Force quit
    log_info "Force quitting session..."
    call_api "stop_session" "{\"session_ids\": \"$session_id\", \"force_quit\": true}" "$USER_TOKEN" 200
    report_success "Force quit request sent"

    wait_for_sessions_removed "$session_id"

    log_test_end "session_force_quit"
}

test_session_project() {
    CURRENT_TEST="session_project"
    log_test_start "Session with Project"

    if [ -z "$TEST_PROJECT_ID" ] || [ -z "$TEST_PROJECT_DIR" ]; then
        report_skip "TEST_PROJECT_ID or TEST_PROJECT_DIR not configured"
        log_test_end "session_project"
        return 0
    fi

    local launch_params
    launch_params=$(build_launch_params "API:ProjectSession")

    # Launch RStudio with project
    call_api "launch_session" "{\"workbench\":\"RStudio\", \"project_id\": \"$TEST_PROJECT_ID\", \"working_directory\":\"$TEST_PROJECT_DIR\", \"launch_parameters\":$launch_params, \"username\":\"${SESSION_USER1}\"}" "$USER_TOKEN" 200
    local session1="$LAST_SESSION_ID"
    assert_not_empty "$session1" "Launched RStudio with project"

    if wait_for_sessions_running 1; then
        call_api "stop_session" "{\"session_ids\": \"$session1\"}" "$USER_TOKEN" 200
        wait_for_sessions_removed "$session1"
    else
        log_warn "RStudio with project failed to start"
        call_api "stop_session" "{\"session_ids\": \"$session1\"}" "$USER_TOKEN" 200
        wait_for_sessions_removed "$session1" 30
    fi

    # Launch VS Code with project
    call_api "launch_session" "{\"workbench\":\"VS Code\", \"project_id\": \"$TEST_PROJECT_ID\", \"working_directory\":\"$TEST_PROJECT_DIR\", \"launch_parameters\":$launch_params, \"username\":\"${SESSION_USER1}\"}" "$USER_TOKEN" 200
    local session2="$LAST_SESSION_ID"
    assert_not_empty "$session2" "Launched VS Code with project"

    if wait_for_sessions_running 1; then
        call_api "stop_session" "{\"session_ids\": \"$session2\"}" "$USER_TOKEN" 200
        wait_for_sessions_removed "$session2"
    else
        log_warn "VS Code with project failed to start"
        call_api "stop_session" "{\"session_ids\": \"$session2\"}" "$USER_TOKEN" 200
        wait_for_sessions_removed "$session2" 30
    fi

    log_test_end "session_project"
}

test_jobs_basic() {
    CURRENT_TEST="jobs_basic"
    log_test_start "Basic Workbench Jobs"

    # Test validation errors
    call_api "launch_job" "{\"job\":{\"NOT_cluster\":\"${CLUSTER}\", \"name\":\"JobTest\", \"exe\":\"/bin/bash\", \"args\":[\"-c\",\"R -f /tmp/JobTest.R\"]}}" "$USER_TOKEN" 400
    report_success "Missing cluster parameter rejected"

    call_api "launch_job" "{\"job\":{\"cluster\":\"${CLUSTER}\", \"name\":\"JobTest\", \"NOT_exe\":\"/bin/bash\", \"args\":[\"-c\",\"R -f /tmp/JobTest.R\"]}}" "$USER_TOKEN" 400
    report_success "Missing exe parameter rejected"

    # Launch a job
    call_api "launch_job" "{\"job\":{\"cluster\":\"${CLUSTER}\", \"name\":\"JobTest.R\", \"exe\":\"/bin/bash\", \"environment\":[{\"name\":\"RSTUDIO_WORKBENCH_JOB\", \"value\":\"1\"}], \"tags\":[\"rstudio-r-script-job:/tmp/JobTest.R\", \"job-runtime-env:R\"], \"args\":[\"-c\",\"R --slave --no-save --no-restore -f /tmp/JobTest.R\"]}}" "$USER_TOKEN" 200
    local job_id="$LAST_JOB_ID"
    assert_not_empty "$job_id" "Launched workbench job"

    # Verify job appears in get_session
    call_api "get_session" '{"include_jobs": true}' "$USER_TOKEN" 200
    if echo ",$ACTIVE_JOB_IDS," | grep -q ",$job_id,"; then
        report_success "Job appears in get_session"
    fi

    # Stop the job
    call_api "stop_job" "{\"job_id\": \"$job_id\"}" "$USER_TOKEN" 200
    report_success "Job stopped"

    wait_for_jobs_complete

    log_test_end "jobs_basic"
}

test_jobs_audited() {
    CURRENT_TEST="jobs_audited"
    log_test_start "Audited Jobs"

    # Launch audited job
    call_api "launch_audited_job" "{\"audited_job\":{\"cluster\":\"${CLUSTER}\", \"name\":\"AuditedJobTest\", \"exe\":\"/bin/bash\", \"args\":[\"-c\",\"R -f /tmp/JobTest.R\"]}}" "$USER_TOKEN" 200
    local job_id="$LAST_AUDITED_JOB_ID"
    assert_not_empty "$job_id" "Launched audited job"

    # Get output (blocks until job completes)
    log_info "Getting audited job output (will block until complete)..."
    call_api "get_audited_job_output" "{\"audited_job_id\": \"$job_id\"}" "$USER_TOKEN" 200
    report_success "Got audited job output"

    wait_for_jobs_complete

    log_test_end "jobs_audited"
}

test_get_session_fields() {
    CURRENT_TEST="get_session_fields"
    log_test_start "Get Session with Field Filtering"

    local launch_params
    launch_params=$(build_launch_params "API:FieldsTest")

    # Launch a session
    call_api "launch_session" "{\"workbench\":\"RStudio\", \"launch_parameters\":$launch_params, \"username\":\"${SESSION_USER1}\"}" "$USER_TOKEN" 200
    local session_id="$LAST_SESSION_ID"
    assert_not_empty "$session_id" "Launched session for fields test"

    if ! wait_for_sessions_running 1; then
        log_warn "Session failed to start, cleaning up..."
        call_api "stop_session" "{\"session_ids\": \"$session_id\"}" "$USER_TOKEN" 200
        wait_for_sessions_removed "$session_id" 30
        log_test_end "get_session_fields"
        return
    fi

    # Test field filtering
    call_api "get_session" '{"fields": ["url", "id", "activity_state", "launch_parameters"]}' "$USER_TOKEN" 200
    report_success "Query with multiple fields"

    call_api "get_session" '{"fields": ["url", "id"]}' "$USER_TOKEN" 200
    report_success "Query with minimal fields"

    # Clean up
    call_api "stop_session" "{\"session_ids\": \"$session_id\"}" "$USER_TOKEN" 200
    wait_for_sessions_removed "$session_id"

    log_test_end "get_session_fields"
}

# ============================================================================
# Test Runner
# ============================================================================

run_test() {
    local test_name="$1"
    
    if [[ ! -v "TESTS[$test_name]" ]]; then
        log_error "Unknown test: $test_name"
        return 1
    fi

    # Clean up before each test
    stop_all_sessions 2>/dev/null || true

    # Run the test function
    "test_$test_name"
}

run_all_tests() {
    log_info "Running all tests..."
    
    # Initial cleanup
    stop_all_sessions

    for test_name in "${TEST_ORDER[@]}"; do
        run_test "$test_name"
    done
}

list_tests() {
    echo ""
    echo "Available tests:"
    echo "───────────────────────────────────────────────────────"
    for test_name in "${TEST_ORDER[@]}"; do
        printf "  %-25s %s\n" "$test_name" "${TESTS[$test_name]}"
    done
    echo ""
}

show_help() {
    cat << EOF

robo-api-test.sh - Workbench API Test Suite

USAGE:
    ./robo-api-test.sh [OPTIONS] [--test <test_name>...]

OPTIONS:
    --help, -h          Show this help message
    --list, -l          List all available tests
    --test, -t <name>   Run specific test(s). Can be repeated for multiple tests.
    --verbose, -v       Enable verbose output
    --json-verbose      Show full JSON responses
    --timeout <secs>    Set wait timeout (default: 60)
    --no-cleanup        Skip initial session cleanup

EXAMPLES:
    ./robo-api-test.sh                      # Run all tests
    ./robo-api-test.sh --list               # List available tests
    ./robo-api-test.sh -t auth_basic        # Run single test
    ./robo-api-test.sh -t session_rstudio -t session_vscode  # Run multiple tests
    ./robo-api-test.sh -v -t session_suspend_resume          # Verbose single test

CONFIGURATION:
    Configure test-tokens-local.sh with:
    - SESSION_USER1, SESSION_USER2: Test user names
    - SERVER_URL: Workbench server URL
    - TEST_PROJECT_ID, TEST_PROJECT_DIR: For project tests
    - CURL_EXTRA_ARGS: Additional curl options (e.g., -v for debug)

EOF
}

print_summary() {
    echo ""
    echo "[$(get_timestamp)] ═══════════════════════════════════════════════════════════════"
    echo "[$(get_timestamp)]                         TEST SUMMARY"
    echo "[$(get_timestamp)] ═══════════════════════════════════════════════════════════════"
    
    if [ $NUM_ERRORS -eq 0 ]; then
        echo -e "[$(get_timestamp)] ${GREEN}All $NUM_SUCCESS tests passed!${NC}"
    else
        echo -e "[$(get_timestamp)] ${RED}FAILED: $NUM_ERRORS${NC}  |  ${GREEN}PASSED: $NUM_SUCCESS${NC}  |  ${YELLOW}SKIPPED: $NUM_SKIPPED${NC}"
    fi
    echo ""
}

# ============================================================================
# Main
# ============================================================================

main() {
    local tests_to_run=()
    local do_cleanup=true

    # Parse arguments
    while [[ $# -gt 0 ]]; do
        case "$1" in
            --help|-h)
                show_help
                exit 0
                ;;
            --list|-l)
                list_tests
                exit 0
                ;;
            --test|-t)
                shift
                while [[ $# -gt 0 && ! "$1" =~ ^- ]]; do
                    tests_to_run+=("$1")
                    shift
                done
                ;;
            --verbose|-v)
                TEST_VERBOSE=true
                shift
                ;;
            --json-verbose)
                JSON_VERBOSE=true
                shift
                ;;
            --timeout)
                WAIT_TIMEOUT="$2"
                shift 2
                ;;
            --no-cleanup)
                do_cleanup=false
                shift
                ;;
            *)
                log_error "Unknown option: $1"
                show_help
                exit 1
                ;;
        esac
    done

    echo ""
    echo -e "[$(get_timestamp)] ${CYAN}╔═══════════════════════════════════════════════════════════════╗${NC}"
    echo -e "[$(get_timestamp)] ${CYAN}║           ROBO API TEST - Workbench API Test Suite            ║${NC}"
    echo -e "[$(get_timestamp)] ${CYAN}╚═══════════════════════════════════════════════════════════════╝${NC}"
    echo ""
    echo "[$(get_timestamp)] Server: $SERVER_URL"
    echo "[$(get_timestamp)] User: $SESSION_USER1"
    echo "[$(get_timestamp)] Cluster: $CLUSTER"
    echo ""

    if [ ${#tests_to_run[@]} -eq 0 ]; then
        # Run all tests
        if [ "$do_cleanup" = "true" ]; then
            stop_all_sessions
        fi
        run_all_tests
    else
        # Run specific tests
        if [ "$do_cleanup" = "true" ]; then
            stop_all_sessions
        fi
        for test_name in "${tests_to_run[@]}"; do
            run_test "$test_name"
        done
    fi

    print_summary
    exit $NUM_ERRORS
}

main "$@"
