#!/usr/bin/env python3
import os
import requests
import subprocess
import time
import sys
import traceback


# SCIM/NSS Integration Sanity Test Script
# ---------------------------------------
#
# This script provisions users and groups via the SCIM API, assigns group memberships,
# and verifies that NSS (Name Service Switch) integration correctly exposes these users/groups
# to system tools like getent, id, and groups. It also performs cleanup at the end.
#
# Supported and Required Environment Variables:
#   - AUTH_TOKEN (required): SCIM API bearer token. Generate with:
#       rstudio-server generate-api-token user-service '<some token name>' --duration 365
#   - SCIM_BASE_URL (optional): Base URL for SCIM API (default: http://localhost:8787/scim/v2)
#
# Usage:
#   AUTH_TOKEN=<token> python3 test_scim_nss.py
#
# High-Level Script Flow:
#   1. Provisions three users and three groups via SCIM API.
#   2. Assigns users to groups (with specific memberships).
#   3. Waits for NSS cache refresh.
#   4. Verifies users and groups are visible via getent, id, and groups commands.
#   5. Checks group membership correctness.
#   6. Cleans up by deleting all created users and groups.
#
# This script is intended for advanced integration testing and troubleshooting of SCIM/NSS setups.

SCIM_BASE_URL = os.environ.get("SCIM_BASE_URL", "http://localhost:8787/scim/v2")
AUTH_TOKEN = os.environ.get("AUTH_TOKEN")
VERIFY_SSL = False  

if not AUTH_TOKEN:
    print("Please set the AUTH_TOKEN environment variable.", file=sys.stderr)
    sys.exit(1)

HEADERS = {
    "Authorization": f"Bearer {AUTH_TOKEN}",
    "Content-Type": "application/json"
}

USERS = [
    {
        "schemas": ["urn:ietf:params:scim:schemas:core:2.0:User"],
        "userName": "alice",
        "name": {"givenName": "Alice", "familyName": "Anderson"},
        "active": True
    },
    {
        "schemas": ["urn:ietf:params:scim:schemas:core:2.0:User"],
        "userName": "bob",
        "name": {"givenName": "Bob", "familyName": "Brown"},
        "active": True
    },
    {
        "schemas": ["urn:ietf:params:scim:schemas:core:2.0:User"],
        "userName": "carol",
        "name": {"givenName": "Carol", "familyName": "Clark"},
        "active": True
    },
]
GROUPS = [
    {
        "schemas": ["urn:ietf:params:scim:schemas:core:2.0:Group"],
        "displayName": "devs",
        "members": []
    },
    {
        "schemas": ["urn:ietf:params:scim:schemas:core:2.0:Group"],
        "displayName": "admins",
        "members": []
    },
    {
        "schemas": ["urn:ietf:params:scim:schemas:core:2.0:Group"],
        "displayName": "qa",
        "members": []
    },
]

def scim_create_user(user):
    try:
        resp = requests.post(
            f"{SCIM_BASE_URL}/Users",
            json=user,
            headers=HEADERS,
            verify=VERIFY_SSL,
        )
        print(f"SCIM create user response: {resp.status_code} {resp.text}")
        
        # Handle 409 Conflict specially (user may already exist)
        if resp.status_code == 409:
            print(f"User {user['userName']} already exists, trying to retrieve it")
            # Try to get the user by username
            get_resp = requests.get(
                f"{SCIM_BASE_URL}/Users?filter=userName%20eq%20%22{user['userName']}%22",
                headers=HEADERS,
                verify=VERIFY_SSL,
            )
            if get_resp.status_code == 200:
                results = get_resp.json()
                if results.get('totalResults', 0) > 0 and results.get('Resources'):
                    print(f"Retrieved existing user {user['userName']}")
                    return results['Resources'][0]
            
            # If we couldn't retrieve the user, then raise the original error
            resp.raise_for_status()
        else:
            resp.raise_for_status()
            
        return resp.json()
    except Exception as e:
        print(f"Error creating user {user['userName']}: {e}")
        traceback.print_exc()
        sys.exit(1)

def scim_create_group(group):
    try:
        resp = requests.post(
            f"{SCIM_BASE_URL}/Groups",
            json=group,
            headers=HEADERS,
            verify=VERIFY_SSL,
        )
        print(f"SCIM create group response: {resp.status_code} {resp.text}")
        
        # Handle 409 Conflict specially (group may already exist)
        if resp.status_code == 409:
            print(f"Group {group['displayName']} already exists, trying to retrieve it")
            # Try to get the group by displayName
            get_resp = requests.get(
                f"{SCIM_BASE_URL}/Groups?filter=displayName%20eq%20%22{group['displayName']}%22",
                headers=HEADERS,
                verify=VERIFY_SSL,
            )
            if get_resp.status_code == 200:
                results = get_resp.json()
                if results.get('totalResults', 0) > 0 and results.get('Resources'):
                    print(f"Retrieved existing group {group['displayName']}")
                    return results['Resources'][0]
            
            # If we couldn't retrieve the group, then raise the original error
            resp.raise_for_status()
        else:
            resp.raise_for_status()
            
        return resp.json()
    except Exception as e:
        print(f"Error creating group {group['displayName']}: {e}")
        traceback.print_exc()
        sys.exit(1)

def scim_add_user_to_group(group_id, user_id):
    patch = {
        "schemas": ["urn:ietf:params:scim:api:messages:2.0:PatchOp"],
        "Operations": [{
            "op": "add",
            "path": "members",
            "value": [{"value": user_id}]
        }]
    }
    try:
        resp = requests.patch(
            f"{SCIM_BASE_URL}/Groups/{group_id}",
            json=patch,
            headers=HEADERS,
            verify=VERIFY_SSL,
        )
        print(f"SCIM add user to group response: {resp.status_code} {resp.text}")
        
        # Handle 409 Conflict specially (user may already be a member)
        if resp.status_code == 409:
            print(f"User {user_id} might already be a member of group {group_id}, checking")
            # Get the current group to check membership
            get_resp = requests.get(
                f"{SCIM_BASE_URL}/Groups/{group_id}",
                headers=HEADERS,
                verify=VERIFY_SSL,
            )
            if get_resp.status_code == 200:
                group_data = get_resp.json()
                # Check if the user is already a member
                if 'members' in group_data:
                    for member in group_data['members']:
                        if member.get('value') == user_id:
                            print(f"User {user_id} is already a member of group {group_id}")
                            return group_data
            
            # If we couldn't confirm membership, raise the original error
            resp.raise_for_status()
        else:
            resp.raise_for_status()
            
        return resp.json()
    except Exception as e:
        print(f"Error adding user {user_id} to group {group_id}: {e}")
        traceback.print_exc()
        sys.exit(1)

def scim_delete_user(user_id):
    try:
        resp = requests.delete(
            f"{SCIM_BASE_URL}/Users/{user_id}",
            headers=HEADERS,
            verify=VERIFY_SSL,
        )
        print(f"SCIM delete user response: {resp.status_code} {resp.text}")
        
        # Handle 404 gracefully - user may already be deleted
        if resp.status_code == 404:
            print(f"User {user_id} already deleted or doesn't exist")
            return
        elif resp.status_code != 204:
            # For delete operations, 204 is success; anything else is an error
            resp.raise_for_status()
    except Exception as e:
        print(f"Error deleting user {user_id}: {e}")
        traceback.print_exc()

def scim_delete_group(group_id):
    try:
        resp = requests.delete(
            f"{SCIM_BASE_URL}/Groups/{group_id}",
            headers=HEADERS,
            verify=VERIFY_SSL,
        )
        print(f"SCIM delete group response: {resp.status_code} {resp.text}")
        
        # Handle 404 gracefully - group may already be deleted
        if resp.status_code == 404:
            print(f"Group {group_id} already deleted or doesn't exist")
            return
        elif resp.status_code != 204:
            # For delete operations, 204 is success; anything else is an error
            resp.raise_for_status()
    except Exception as e:
        print(f"Error deleting group {group_id}: {e}")
        traceback.print_exc()

def run_cmd(cmd, retries=0, delay=1):
    """
    Run a command with optional retries
    
    Args:
        cmd: The command to run
        retries: Number of times to retry on non-zero return code
        delay: Seconds to wait between retries
    
    Returns:
        Tuple of (stdout, return_code)
    """
    attempt = 0
    while True:
        attempt += 1
        print(f"Running command: {' '.join(cmd)} (attempt {attempt})")
        result = subprocess.run(cmd, capture_output=True, text=True)
        print(f"Command output: {result.stdout.strip()}")
        
        if result.returncode == 0:
            return result.stdout.strip(), 0
            
        print(f"Command error: {result.stderr.strip()}")
        if attempt > retries:
            # Don't return empty result on error, return both stdout and error code
            return result.stdout.strip(), result.returncode
            
        print(f"Retrying in {delay} seconds...")
        time.sleep(delay)

def main():
    print("Provisioning users and groups via SCIM API...")
    
    # Create users with retry
    users = []
    for user_data in USERS:
        try:
            users.append(scim_create_user(user_data))
        except Exception as e:
            print(f"Failed to create user {user_data['userName']}: {e}")
            traceback.print_exc()
            sys.exit(1)
    
    # Create groups with retry
    groups = []
    for group_data in GROUPS:
        try:
            groups.append(scim_create_group(group_data))
        except Exception as e:
            print(f"Failed to create group {group_data['displayName']}: {e}")
            traceback.print_exc()
            sys.exit(1)
    
    # Assign memberships with retry
    # alice: devs, admins
    # bob: devs, qa
    # carol: qa
    try:
        scim_add_user_to_group(groups[0]["id"], users[0]["id"])  # devs <- alice
        scim_add_user_to_group(groups[1]["id"], users[0]["id"])  # admins <- alice
        scim_add_user_to_group(groups[0]["id"], users[1]["id"])  # devs <- bob
        scim_add_user_to_group(groups[2]["id"], users[1]["id"])  # qa <- bob
        scim_add_user_to_group(groups[2]["id"], users[2]["id"])  # qa <- carol
    except Exception as e:
        print(f"Failed to add users to groups: {e}")
        traceback.print_exc()
        # Continue with test, as some memberships might have been created

    print("Waiting for NSS to refresh...")
    # Wait a bit longer to ensure NSS cache is refreshed
    time.sleep(10)  # Increased from 5

    # Look up users by name and UID with retries
    for user in users:
        print(f"\nChecking user: {user['userName']}")
        # Use up to 3 retries with 2 second delays when checking for users
        passwd_out, rc = run_cmd(["getent", "passwd", user["userName"]], retries=3, delay=2)
        if not passwd_out or rc != 0:
            print(f"getent passwd {user['userName']} returned no output or error!")
        print(f"getent passwd {user['userName']}: {passwd_out}")
        assert user["userName"] in passwd_out, f"User {user['userName']} not found in NSS"

        uid = passwd_out.split(":")[2]
        passwd_by_uid, rc = run_cmd(["getent", "passwd", uid], retries=3, delay=2)
        if not passwd_by_uid or rc != 0:
            print(f"getent passwd {uid} returned no output or error!")
        print(f"getent passwd {uid}: {passwd_by_uid}")
        assert user["userName"] in passwd_by_uid, f"User {user['userName']} not found by UID"

        # id and groups commands
        id_out, _ = run_cmd(["id", user["userName"]], retries=3, delay=2)
        groups_out, _ = run_cmd(["groups", user["userName"]], retries=3, delay=2)

    # Look up groups by name and GID, and check membership with retries
    for group in groups:
        print(f"\nChecking group: {group['displayName']}")
        group_out, rc = run_cmd(["getent", "group", group["displayName"]], retries=3, delay=2)
        if not group_out or rc != 0:
            print(f"getent group {group['displayName']} returned no output or error!")
        print(f"getent group {group['displayName']}: {group_out}")
        assert group["displayName"] in group_out, f"Group {group['displayName']} not found in NSS"

        gid = group_out.split(":")[2]
        group_by_gid, rc = run_cmd(["getent", "group", gid], retries=3, delay=2)
        if not group_by_gid or rc != 0:
            print(f"getent group {gid} returned no output or error!")
        print(f"getent group {gid}: {group_by_gid}")
        assert group["displayName"] in group_by_gid, f"Group {group['displayName']} not found by GID"

    # Advanced: Check group membership logic with retries
    devs_out, rc = run_cmd(["getent", "group", "devs"], retries=3, delay=2)
    assert rc == 0, "Could not get devs group"
    devs_members = devs_out.split(":")[-1].strip().split(",")
    print(f"devs group members: {devs_members}")
    assert "alice" in devs_members and "bob" in devs_members, "devs group membership incorrect"
    
    admins_out, rc = run_cmd(["getent", "group", "admins"], retries=3, delay=2)
    assert rc == 0, "Could not get admins group"
    admins_members = admins_out.split(":")[-1].strip().split(",")
    print(f"admins group members: {admins_members}")
    assert "alice" in admins_members, "admins group membership incorrect"
    
    qa_out, rc = run_cmd(["getent", "group", "qa"], retries=3, delay=2)
    assert rc == 0, "Could not get qa group"
    qa_members = qa_out.split(":")[-1].strip().split(",")
    print(f"qa group members: {qa_members}")
    assert "bob" in qa_members and "carol" in qa_members, "qa group membership incorrect"

    print("\nAll advanced NSS checks passed.")

    # Cleanup
    print("\nCleaning up users and groups...")
    
    # Delete users - continue on errors
    for user in users:
        try:
            scim_delete_user(user["id"])
        except Exception as e:
            print(f"Warning: Failed to delete user {user['userName']}: {e}")
            # Continue with other deletions
    
    # Delete groups - continue on errors
    for group in groups:
        try:
            scim_delete_group(group["id"])
        except Exception as e:
            print(f"Warning: Failed to delete group {group['displayName']}: {e}")
            # Continue with other deletions
    
    print("Cleanup complete")

if __name__ == "__main__":
    try:
        main()
    except Exception as e:
        print(f"FAILED: {e}", file=sys.stderr)
        traceback.print_exc()
